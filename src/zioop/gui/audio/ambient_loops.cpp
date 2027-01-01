#include "zioop/gui/audio/ambient_loops.hpp"

#include <raymath.h>

#include "zioop/gui/audio/listener.hpp"
#include "zioop/gui/audio/sound_files.hpp"

import std;

namespace gui::audio {
    namespace {
        struct Voice {
            std::string_view name;
            float reach;
            float gain;
        };

        constexpr std::array<Voice, 5> LANDSCAPE{{
            {"cascade", 3.2f, 2.1f},
            {"fontaine", 1.9f, 2.1f},
            {"ruisseau", 1.5f, 1.26f},
            {"feu_camp", 1.7f, 3.36f},
            {"torche", 0.9f, 1.68f}
        }};

        constexpr float DAY_GAIN = 1.25f;
        constexpr float NIGHT_GAIN = 1.5f;

        Music loadLoop(const std::string_view name) {
            const auto path = SoundPath(name);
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

    void AmbientLoops::load() {
        m_day.music = loadLoop("jour");
        m_night.music = loadLoop("nuit");
        for (std::size_t kind = 0; kind < m_landscape.size(); ++kind) {
            m_landscape[kind].music = loadLoop(LANDSCAPE[kind].name);
        }
    }

    void AmbientLoops::unload() const {
        const auto unload = [](const Loop &loop) {
            if (IsMusicValid(loop.music)) {
                UnloadMusicStream(loop.music);
            }
        };
        unload(m_day);
        unload(m_night);
        std::ranges::for_each(m_landscape, unload);
    }

    void AmbientLoops::update(const float deltaTime, const Camera3D &ears, const float night, const std::span<const SoundSource> sources) {
        play(m_day, DAY_GAIN * (1.0f - night), 0.0f, deltaTime);
        play(m_night, NIGHT_GAIN * night, 0.0f, deltaTime);

        for (std::size_t kind = 0; kind < m_landscape.size(); ++kind) {
            const auto &[name, reach, gain] = LANDSCAPE[kind];
            float power = 0.0f, side = 0.0f;
            for (const SoundSource &source: sources) {
                if (static_cast<std::size_t>(source.kind) == kind) {
                    const auto [distance, pan] = Hear(ears, source.position);
                    const float level = gain / (1.0f + distance * distance / (reach * reach));
                    power += level * level;
                    side += level * level * pan;
                }
            }
            play(m_landscape[kind], std::sqrt(power), power > 0.0f ? side / power : 0.0f, deltaTime);
        }
    }

    void AmbientLoops::play(Loop &loop, const float gain, const float pan, const float deltaTime) {
        if (!IsMusicValid(loop.music)) {
            return;
        }
        const float share = 1.0f - std::exp(-6.0f * deltaTime);
        loop.gain = Lerp(loop.gain, gain, share);
        loop.pan = Lerp(loop.pan, pan, share);
        SetMusicVolume(loop.music, loop.gain / CENTER_LEVEL);
        SetMusicPan(loop.music, RaylibPan(loop.pan));
        UpdateMusicStream(loop.music);
    }
}
