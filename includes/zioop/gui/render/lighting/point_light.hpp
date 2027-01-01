#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    struct PointLight {
        Vector3 position{};
        Vector3 color{};
        float radius{1.0f};
        bool priority{false};
    };

    struct GroundMark {
        Vector3 position{};
        float radius{0.5f};
        float strength{0.0f};
        float heat{0.0f};
        bool storm{false};
    };
}
