#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/lighting.hpp"

import std;


namespace gui::render {
    [[nodiscard]] std::generator<PointLight> AgentLights(const FrameView &view, float night);
}
