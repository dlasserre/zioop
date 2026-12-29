#pragma once

#include <raylib.h>

import std;

namespace gui {
    [[nodiscard]] Color AgentColor(std::size_t id);

    [[nodiscard]] Color TeamColor(std::size_t team);

    [[nodiscard]] Color ModelColor(std::size_t index);

    [[nodiscard]] Color LevelColor(std::size_t level);

    [[nodiscard]] float LevelIntensity(std::size_t level);

    [[nodiscard]] Vector3 ColorVector(Color color, float scale);

    [[nodiscard]] Color HealthColor(float ratio);
}
