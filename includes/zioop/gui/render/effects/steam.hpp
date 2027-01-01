#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    inline constexpr Color EmberOrange{255, 130, 40, 255};
    inline constexpr Color EmberWhite{255, 225, 170, 255};

    void drawSteam(const FrameView &view, Vector3 position, float size, float strength, float night);

    void drawHotSpark(const FrameView &view, Vector3 position, Vector3 speed, float width, float strength, bool light);
}
