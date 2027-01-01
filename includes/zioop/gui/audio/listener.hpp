#pragma once

#include <raylib.h>

import std;

namespace gui::audio {
    inline constexpr float CENTER_LEVEL = 0.6875f;

    struct Heard {
        float distance{0.0f};
        float pan{0.0f};
    };

    [[nodiscard]] Heard Hear(const Camera3D &ears, Vector3 place);

    [[nodiscard]] float RaylibPan(float pan);
}
