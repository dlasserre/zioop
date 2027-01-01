#pragma once

#include <raylib.h>

#include "zioop/gui/scene/history.hpp"

import std;

namespace gui::ui {
    inline constexpr Color FAILURE{232, 55, 44, 255};

    [[nodiscard]] Color ActionColor(scene::ActionType type);

    void DrawActionIcon(const scene::ActionView &action, Vector2 center, bool hovered);
}
