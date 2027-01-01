#pragma once

#include <raylib.h>

#include "zioop/gui/scene/history.hpp"

import std;

namespace gui::ui {
    inline constexpr Color Failure{232, 55, 44, 255};

    [[nodiscard]] Color actionColor(scene::ActionType type);

    void drawActionIcon(const scene::ActionView &action, Vector2 center, bool hovered);
}
