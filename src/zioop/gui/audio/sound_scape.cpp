#include "zioop/gui/audio/sound_scape.hpp"

#include "zioop/gui/assets.hpp"
#include <raymath.h>

import std;


namespace gui::audio {
    namespace {
        struct CueSound {
            std::string_view name;
            float gain{1.0f};
        };

        // The sounds of each cue, in the order of scene::Weapon: claws, fire, lightning, iron, glow.
        constexpr std::array<std::array<CueSound, 5>, 10> Cues{{
            {{{"griffe_coup"}, {"feu_souffle"}, {"foudre_charge"}, {"forge_coup"}, {"lueur_coup"}}},
            {{{"griffe_impact"}, {"feu_impact"}, {"foudre_impact"}, {"forge_impact"}, {"lueur_impact"}}},
            {{{"mort_lumiere", 1.25f}, {"mort_feu"}, {"mort_orage"}, {"mort_forge"}, {"mort_lumiere", 1.25f}}},
            {{{"nait_lumiere"}, {"nait_feu"}, {"nait_orage"}, {"nait_forge", 0.75f}, {"nait_lumiere"}}},
            {{{"niveau_gagne"}}},
            {{{"soin", 1.15f}}},
            {{{"appel", 1.15f}}},
            {{{"ramasse"}}},
            {{{"cadeau"}}},
            {{{"pas", 0.4f}}}
        }};

        // A sound of the landscape: at the distance "reach", half of it is left.
        struct Voice {
            std::string_view name;
            float reach;
            float gain;
        };

        // In the order of SoundSource::Kind.
        constexpr std::array<Voice, 5> Landscape{{
            {"cascade", 3.2f, 2.1f},
            {"fontaine", 1.9f, 2.1f},
            {"ruisseau", 1.5f, 1.26f},
            {"feu_camp", 1.7f, 3.36f},
            {"torche", 0.9f, 1.68f}
        }};

        constexpr float DayGain = 1.25f;
        constexpr float NightGain = 1.5f;
        constexpr float CueGain = 0.68f;
        constexpr float CenterLevel = 0.6875f; // What raylib keeps of a sound placed in the middle.
        constexpr float Loudest = 0.84f;

        std::string soundPath(const std::string_view name) {
            return assetPath(std::format("sons/{}.ogg", name));
        }

        std::filesystem::path settingsPath() {
            return std::filesystem::path(GetApplicationDirectory()) / "son.txt";
        }

        // Many sounds at once can be too loud: turns them down at once, then slowly up again.
        // Called by the thread of the sound card, with a left and a right value for each frame.
        void limit(void *buffer, const unsigned int frames) {
            static float gain = 1.0f;
            const std::span samples(static_cast<float *>(buffer), static_cast<std::size_t>(frames) * 2);
            for (std::size_t i = 0; i < samples.size(); i += 2) {
                const float peak = std::max(std::abs(samples[i]), std::abs(samples[i + 1]));
                const float wanted = peak > Loudest ? Loudest / peak : 1.0f;
                gain = std::min(wanted, gain + (1.0f - gain) * 0.00015f);
                samples[i] *= gain;
                samples[i + 1] *= gain;
            }
        }

        // In raylib, 1 is on the left and 0 on the right.
        float raylibPan(const float pan) {
            return 0.5f - 0.5f * pan;
        }

        // True for the only frame in which this age goes past this moment.
        bool passes(const float age, const float moment, const float deltaTime) {
            constexpr float tiny = 0.0001f;
            return age > moment + tiny && age - deltaTime <= moment + tiny;
        }

        // One file, or the same sound recorded three times.
        std::vector<std::string> filesOf(const std::string_view name) {
            if (const auto path = soundPath(name); FileExists(path.c_str())) {
                return {path};
            }
            std::vector<std::string> files;
            for (int number = 1; number <= 3; ++number) {
                if (const auto path = soundPath(std::format("{}_{}", name, number)); FileExists(path.c_str())) {
                    files.push_back(path);
                }
            }
            return files;
        }

        Music loadLoop(const std::string_view name) {
            const auto path = soundPath(name);
            if (!FileExists(path.c_str())) {
                return {};
            }
            Music music = LoadMusicStream(path.c_str());
            if (IsMusicValid(music)) {
                music.looping = true;
                SetMusicVolume(music, 0.0f);
                PlayMusicStream(music);
            }
            return music;
        }
    }

    SoundScape::SoundScape() {
        InitAudioDevice();
        m_ready = IsAudioDeviceReady();
        if (!m_ready) {
            return;
        }
        SetAudioStreamBufferSizeDefault(8192); // A slow frame must not cut the landscape.
        AttachAudioMixedProcessor(limit);

        for (std::size_t cue = 0; cue < m_cues.size(); ++cue) {
            for (std::size_t weapon = 0; weapon < Weapons; ++weapon) {
                for (const auto &path: filesOf(Cues[cue][weapon].name)) {
                    const Sound sound = LoadSound(path.c_str());
                    if (!IsSoundValid(sound)) {
                        continue;
                    }
                    Recording recording;
                    recording.voices.fill(sound);
                    for (Sound &voice: recording.voices | std::views::drop(1)) {
                        voice = LoadSoundAlias(sound);
                    }
                    m_cues[cue][weapon].recordings.push_back(recording);
                }
            }
        }
        m_day.music = loadLoop("jour");
        m_night.music = loadLoop("nuit");
        for (std::size_t kind = 0; kind < m_landscape.size(); ++kind) {
            m_landscape[kind].music = loadLoop(Landscape[kind].name);
        }

        std::ifstream(settingsPath()) >> m_volume >> m_muted;
        m_volume = std::isfinite(m_volume) ? Clamp(m_volume, 0.0f, 1.0f) : 1.0f;
        applyVolume();
    }

    SoundScape::~SoundScape() {
        if (!m_ready) {
            return;
        }
        for (const Variants &sound: m_cues | std::views::join) {
            for (const Recording &recording: sound.recordings) {
                for (const Sound &voice: recording.voices | std::views::drop(1)) {
                    UnloadSoundAlias(voice);
                }
                UnloadSound(recording.voices.front());
            }
        }
        const auto unload = [](const Loop &loop) {
            if (IsMusicValid(loop.music)) {
                UnloadMusicStream(loop.music);
            }
        };
        unload(m_day);
        unload(m_night);
        std::ranges::for_each(m_landscape, unload);
        DetachAudioMixedProcessor(limit);
        CloseAudioDevice();
    }

    void SoundScape::update(const float deltaTime, const Camera3D &camera, const float night,
                            const std::span<const SoundSource> sources, const scene::SceneState &scene) {
        if (!m_ready) {
            return;
        }
        m_ears = camera;
        playLoops(deltaTime, night, sources);
        // After a long stop, what the monsters did meanwhile is already old.
        if (deltaTime < 0.5f) {
            playCues(deltaTime, scene);
        }
    }

    void SoundScape::playLoops(const float deltaTime, const float night, const std::span<const SoundSource> sources) {
        playLoop(m_day, DayGain * (1.0f - night), 0.0f, deltaTime);
        playLoop(m_night, NightGain * night, 0.0f, deltaTime);

        // All the torches share one recording: their powers add up, and the closest ones choose the side.
        for (std::size_t kind = 0; kind < m_landscape.size(); ++kind) {
            const auto &[name, reach, gain] = Landscape[kind];
            float power = 0.0f, side = 0.0f;
            for (const SoundSource &source: sources) {
                if (static_cast<std::size_t>(source.kind) == kind) {
                    const auto [distance, pan] = hear(source.position);
                    const float level = gain / (1.0f + distance * distance / (reach * reach));
                    power += level * level;
                    side += level * level * pan;
                }
            }
            playLoop(m_landscape[kind], std::sqrt(power), power > 0.0f ? side / power : 0.0f, deltaTime);
        }
    }

    void SoundScape::playLoop(Loop &loop, const float gain, const float pan, const float deltaTime) {
        if (!IsMusicValid(loop.music)) {
            return;
        }
        const float share = 1.0f - std::exp(-6.0f * deltaTime);
        loop.gain = Lerp(loop.gain, gain, share);
        loop.pan = Lerp(loop.pan, pan, share);
        SetMusicVolume(loop.music, loop.gain / CenterLevel);
        SetMusicPan(loop.music, raylibPan(loop.pan));
        UpdateMusicStream(loop.music);
    }

    void SoundScape::playCues(const float deltaTime, const scene::SceneState &scene) {
        const auto passed = [&](const float age, const float moment) { return passes(age, moment, deltaTime); };

        for (const scene::Blow &blow: scene.blows()) {
            if (passed(blow.age, -blow.delay)) {
                play(Cue::Blow, Vector3Subtract(blow.place, blow.direction), blow.weapon);
            }
            if (passed(blow.age, 0.0f)) {
                play(Cue::Hit, blow.place, blow.weapon);
            }
        }
        for (const scene::Corpse &corpse: scene.corpses()) {
            if (passed(corpse.age, 0.0f)) {
                play(Cue::Death, corpse.motion.current, WeaponOf(corpse.motion), corpse.peaceful ? 0.6f : 1.0f);
            }
        }
        for (const scene::AgentMotion &motion: scene.motions() | std::views::values) {
            if (passed(motion.age, 0.0f)) {
                play(Cue::Birth, motion.current, WeaponOf(motion));
            }
            if (motion.burst > 0.0f && passed(scene::BurstDuration - motion.burst, 0.0f)) {
                play(Cue::LevelUp, motion.current);
            }
            const bool walks = motion.from.x != motion.target.x || motion.from.z != motion.target.z;
            if (walks && (passed(motion.elapsed, 0.12f) || passed(motion.elapsed, 0.47f))) {
                play(Cue::Step, motion.current);
            }
        }
        const auto playAt = [&](const Cue cue, const std::size_t id) {
            if (const auto found = scene.motions().find(id); found != scene.motions().end()) {
                play(cue, found->second.current);
            }
        };
        for (const scene::Care &care: scene.cares()) {
            if (passed(care.age, 0.0f)) {
                playAt(Cue::Care, care.id);
            }
        }
        for (const scene::Call &call: scene.calls()) {
            if (passed(call.age, 0.0f)) {
                playAt(Cue::Call, call.callerId);
            }
        }
        for (const scene::GiftFlight &gift: scene.gifts()) {
            if (passed(gift.age, 0.0f)) {
                play(Cue::Gift, gift.from);
            }
        }
        for (const scene::HarvestSpot &spot: scene.harvest().spots()) {
            for (const scene::HarvestItem &item: spot.items | std::views::join) {
                if (item.taker && passed(item.leaving, 0.0f)) {
                    playAt(Cue::Take, *item.taker);
                }
            }
        }
    }

    void SoundScape::play(const Cue cue, const Vector3 place, const scene::Weapon weapon, const float gain) {
        const auto row = static_cast<std::size_t>(cue), column = static_cast<std::size_t>(weapon);
        Variants &sound = m_cues[row][column];
        // Two of the same at the same time only sound like a louder one.
        const double now = GetTime();
        if (sound.recordings.empty() || now - sound.lastStart < 0.05) {
            return;
        }
        sound.lastStart = now;
        Recording &recording = sound.recordings[sound.next++ % sound.recordings.size()];
        const Sound &voice = recording.voices[recording.next++ % recording.voices.size()];

        const auto [distance, pan] = hear(place);
        const float away = std::max(distance - 2.5f, 0.0f) / 14.0f; // Full strength when it is close.
        SetSoundVolume(voice, CueGain * Cues[row][column].gain * gain / (1.0f + away * away) / CenterLevel);
        SetSoundPan(voice, raylibPan(pan));
        PlaySound(voice);
    }

    SoundScape::Heard SoundScape::hear(const Vector3 place) const {
        const Vector3 forward = Vector3Subtract(m_ears.target, m_ears.position);
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, m_ears.up));
        const Vector3 way = Vector3Subtract(place, m_ears.position);
        const float distance = Vector3Length(way);
        // Never on one side only: it would be unpleasant with headphones.
        return {distance, distance > 0.0f ? 0.6f * Vector3DotProduct(way, right) / distance : 0.0f};
    }

    void SoundScape::setVolume(const float volume) {
        m_volume = Clamp(volume, 0.0f, 1.0f);
        m_muted = false;
        applyVolume();
    }

    void SoundScape::toggleMute() {
        m_muted = !m_muted;
        applyVolume();
        saveSettings();
    }

    void SoundScape::applyVolume() const {
        if (m_ready) {
            SetMasterVolume(m_muted ? 0.0f : m_volume * m_volume); // The ear hears it as a regular slider.
        }
    }

    void SoundScape::saveSettings() const {
        std::ofstream(settingsPath()) << m_volume << ' ' << m_muted << '\n';
    }
}
