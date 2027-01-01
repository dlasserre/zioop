#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawHarvestGlow(const FrameView &view, float night);

    void collectHarvestLights(const FrameView &view, float night, std::vector<PointLight> &lights);
}
