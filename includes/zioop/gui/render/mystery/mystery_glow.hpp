#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawMysteryGlow(const FrameView &view, float night);

    void CollectMysteryLights(const FrameView &view, float night, std::vector<PointLight> &lights);
}
