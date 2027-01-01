#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"

import std;

namespace gui::render {
    void drawBloom(const FrameView &view, const Impact &impact, bool light);

    void drawPollen(const FrameView &view, const Impact &impact);
}
