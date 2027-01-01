#pragma once

#include <raylib.h>

#include "zioop/gui/audio/sound_source.hpp"

import std;

namespace gui::audio {
    class AmbientLoops {
    public:
        void load();

        void unload() const;

        void update(float deltaTime, const Camera3D &ears, float night, std::span<const SoundSource> sources);

    private:
        struct Loop {
            Music music{};
            float gain{0.0f};
            float pan{0.0f};
        };

        static void play(Loop &loop, float gain, float pan, float deltaTime);

        Loop m_day;
        Loop m_night;
        std::array<Loop, static_cast<std::size_t>(SoundSource::Kind::Count)> m_landscape;
    };
}
