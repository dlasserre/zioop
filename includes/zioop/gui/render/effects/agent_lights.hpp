#pragma once

#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"

import std;


namespace gui::render {
    [[nodiscard]] std::generator<PointLight> agentLights(const FrameView &view, float night);
}
