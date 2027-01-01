#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/lighting.hpp"

import std;


namespace gui::render {
    void DrawMysteryBoxes(const FrameView &view);

    // Beams, sparks and halos, after the solid things.
    void DrawMysteryGlow(const FrameView &view, float night);

    void CollectMysteryLights(const FrameView &view, float night, std::vector<PointLight> &lights);
}
