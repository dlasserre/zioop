#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    inline constexpr Color EMBER_ORANGE{255, 130, 40, 255};
    inline constexpr Color EMBER_WHITE{255, 225, 170, 255};

    void DrawSteam(const FrameView &view, Vector3 position, float size, float strength, float night);

    void DrawHotSpark(const FrameView &view, Vector3 position, Vector3 speed, float width, float strength, bool light);
}
