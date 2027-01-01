#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawMysteryGlow(const FrameView &view, float night);

    void collectMysteryLights(const FrameView &view, float night, std::vector<PointLight> &lights);
}
