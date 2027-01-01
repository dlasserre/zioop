#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    [[nodiscard]] Color agentColor(std::size_t id);

    [[nodiscard]] Color teamColor(std::size_t team);

    [[nodiscard]] Color modelColor(std::size_t index);

    [[nodiscard]] Color levelColor(std::size_t level);

    [[nodiscard]] float levelIntensity(std::size_t level);

    [[nodiscard]] Vector3 colorVector(Color color, float scale);

    [[nodiscard]] Color healthColor(float ratio);
}
