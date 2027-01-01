#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"
#include "zioop/gui/render/effects/lightning.hpp"

import std;

namespace gui::render {
    void drawLickingFlames(const FrameView &view, const Impact &impact);

    void drawLeftArcs(const Lightning &lightning, const Impact &impact);

    void drawDentSteam(const FrameView &view, const Impact &impact, float night);
}
