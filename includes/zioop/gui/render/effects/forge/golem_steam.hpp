#pragma once

#include "zioop/gui/render/effects/forge/golem.hpp"
#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawGolemSteam(const FrameView &view, const Golem &golem, float night);

    void DrawGolemShock(const FrameView &view, const Golem &golem, float night);
}
