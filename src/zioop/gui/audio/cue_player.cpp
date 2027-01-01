#include "zioop/gui/audio/cue_player.hpp"

#include <raymath.h>

#include "zioop/gui/audio/listener.hpp"
#include "zioop/gui/audio/sound_files.hpp"

import std;

namespace gui::audio {
    namespace {
        struct CueSound {
            std::string_view name;
            float gain{1.0f};
        };

        constexpr std::array<std::array<CueSound, 5>, 10> CUES{{
            {{{"claw_strike"}, {"fire_breath"}, {"lightning_charge"}, {"forge_strike"}, {"glow_strike"}}},
            {{{"claw_impact"}, {"fire_impact"}, {"lightning_impact"}, {"forge_impact"}, {"glow_impact"}}},
            {{{"death_light", 1.25f}, {"death_fire"}, {"death_storm"}, {"death_forge"}, {"death_light", 1.25f}}},
            {{{"birth_light"}, {"birth_fire"}, {"birth_storm"}, {"birth_forge", 0.75f}, {"birth_light"}}},
            {{{"level_up"}}},
            {{{"heal", 1.15f}}},
            {{{"call", 1.15f}}},
            {{{"pickup"}}},
            {{{"gift"}}},
            {{{"step", 0.4f}}}
        }};

        constexpr float CUE_GAIN = 0.68f;

        bool passes(const float age, const float moment, const float deltaTime) {
            constexpr float tiny = 0.0001f;
            return age > moment + tiny && age - deltaTime <= moment + tiny;
        }
    }

    void CuePlayer::load() {
        for (std::size_t cue = 0; cue < m_cues.size(); ++cue) {
            for (std::size_t weapon = 0; weapon < WEAPONS; ++weapon) {
                for (const auto &path: SoundFiles(CUES[cue][weapon].name)) {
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
    }

    void CuePlayer::unload() const {
        for (const Variants &sound: m_cues | std::views::join) {
            for (const Recording &recording: sound.recordings) {
                for (const Sound &voice: recording.voices | std::views::drop(1)) {
                    UnloadSoundAlias(voice);
                }
                UnloadSound(recording.voices.front());
            }
        }
    }

    void CuePlayer::update(const float deltaTime, const Camera3D &ears, const scene::SceneState &scene) {
        m_ears = ears;
        playFights(scene, deltaTime);
        playLives(scene, deltaTime);
        playExchanges(scene, deltaTime);
    }

    void CuePlayer::playFights(const scene::SceneState &scene, const float deltaTime) {
        for (const scene::Blow &blow: scene.blows()) {
            if (passes(blow.age, -blow.delay, deltaTime)) {
                play(Cue::Blow, Vector3Subtract(blow.place, blow.direction), blow.weapon);
            }
            if (passes(blow.age, 0.0f, deltaTime)) {
                play(Cue::Hit, blow.place, blow.weapon);
            }
        }
        for (const scene::Corpse &corpse: scene.corpses()) {
            if (passes(corpse.age, 0.0f, deltaTime)) {
                play(Cue::Death, corpse.motion.current, WeaponOf(corpse.motion), corpse.peaceful ? 0.6f : 1.0f);
            }
        }
    }

    void CuePlayer::playLives(const scene::SceneState &scene, const float deltaTime) {
        for (const scene::AgentMotion &motion: scene.motions() | std::views::values) {
            if (passes(motion.age, 0.0f, deltaTime)) {
                play(Cue::Birth, motion.current, WeaponOf(motion));
            }
            if (motion.burst > 0.0f && passes(scene::BurstDuration - motion.burst, 0.0f, deltaTime)) {
                play(Cue::LevelUp, motion.current);
            }
            const bool walks = motion.from.x != motion.target.x || motion.from.z != motion.target.z;
            if (walks && (passes(motion.elapsed, 0.12f, deltaTime) || passes(motion.elapsed, 0.47f, deltaTime))) {
                play(Cue::Step, motion.current);
            }
        }
    }

    void CuePlayer::playExchanges(const scene::SceneState &scene, const float deltaTime) {
        for (const scene::Care &care: scene.cares()) {
            if (passes(care.age, 0.0f, deltaTime)) {
                playAt(Cue::Care, care.id, scene);
            }
        }
        for (const scene::Call &call: scene.calls()) {
            if (passes(call.age, 0.0f, deltaTime)) {
                playAt(Cue::Call, call.callerId, scene);
            }
        }
        for (const scene::GiftFlight &gift: scene.gifts()) {
            if (passes(gift.age, 0.0f, deltaTime)) {
                play(Cue::Gift, gift.from);
            }
        }
        for (const scene::HarvestSpot &spot: scene.harvest().spots()) {
            for (const scene::HarvestItem &item: spot.items | std::views::join) {
                if (item.taker && passes(item.leaving, 0.0f, deltaTime)) {
                    playAt(Cue::Take, *item.taker, scene);
                }
            }
        }
    }

    void CuePlayer::playAt(const Cue cue, const std::size_t agentId, const scene::SceneState &scene) {
        if (const auto found = scene.motions().find(agentId); found != scene.motions().end()) {
            play(cue, found->second.current);
        }
    }

    void CuePlayer::play(const Cue cue, const Vector3 place, const scene::Weapon weapon, const float gain) {
        const auto row = static_cast<std::size_t>(cue), column = static_cast<std::size_t>(weapon);
        Variants &sound = m_cues[row][column];
        const double now = GetTime();
        if (sound.recordings.empty() || now - sound.lastStart < 0.05) {
            return;
        }
        sound.lastStart = now;
        Recording &recording = sound.recordings[sound.next++ % sound.recordings.size()];
        const Sound &voice = recording.voices[recording.next++ % recording.voices.size()];

        const auto [distance, pan] = Hear(m_ears, place);
        const float away = std::max(distance - 2.5f, 0.0f) / 14.0f;
        SetSoundVolume(voice, CUE_GAIN * CUES[row][column].gain * gain / (1.0f + away * away) / CENTER_LEVEL);
        SetSoundPan(voice, RaylibPan(pan));
        PlaySound(voice);
    }
}
