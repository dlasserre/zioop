#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawHarvestGlow(const FrameView &view, float night);

    void CollectHarvestLights(const FrameView &view, float night, std::vector<PointLight> &lights);
}
