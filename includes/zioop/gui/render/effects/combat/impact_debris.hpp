#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"

import std;

namespace gui::render {
    void drawImpactDust(const FrameView &view, const Impact &impact, float night);

    void drawImpactClods(const FrameView &view, const Impact &impact, float night);

    void drawSplinters(const FrameView &view, const Impact &impact);
}
