#pragma once

#include <raylib.h>

#include "zioop/gui/audio/ambient_loops.hpp"
#include "zioop/gui/audio/cue_player.hpp"

import std;

namespace gui::audio {
    class SoundScape {
    public:
        SoundScape();

        SoundScape(const SoundScape &) = delete;

        SoundScape &operator=(const SoundScape &) = delete;

        ~SoundScape();

        void update(float deltaTime, const Camera3D &camera, float night,
                    std::span<const SoundSource> sources, const scene::SceneState &scene);

        [[nodiscard]] float volume() const { return m_volume; }

        [[nodiscard]] bool muted() const { return m_muted; }

        void setVolume(float volume);

        void toggleMute();

        void saveSettings() const;

    private:
        void applyVolume() const;

        bool m_ready{false};
        float m_volume{1.0f};
        bool m_muted{false};
        CuePlayer m_cues;
        AmbientLoops m_loops;
    };
}
