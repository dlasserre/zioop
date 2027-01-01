#pragma once

#include "zioop/gui/render/effects/forge/golem.hpp"
#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawGolemSteam(const FrameView &view, const Golem &golem, float night);

    void drawGolemShock(const FrameView &view, const Golem &golem, float night);
}
