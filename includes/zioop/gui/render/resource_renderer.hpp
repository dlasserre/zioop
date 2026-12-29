#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/lighting.hpp"

import std;


namespace gui::render {
    void DrawResources(const FrameView &view, float night);

    // Halo of the springs and of the embers, drawn after the solid things.
    void DrawHarvestGlow(const FrameView &view, float night);

    void CollectHarvestLights(const FrameView &view, float night, std::vector<PointLight> &lights);

    void DrawGiftFlights(const FrameView &view);
}
