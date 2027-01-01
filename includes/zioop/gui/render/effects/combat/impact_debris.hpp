#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"

import std;

namespace gui::render {
    void DrawImpactDust(const FrameView &view, const Impact &impact, float night);

    void DrawImpactClods(const FrameView &view, const Impact &impact, float night);

    void DrawSplinters(const FrameView &view, const Impact &impact);
}
