#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"
#include "zioop/gui/render/effects/lightning.hpp"

import std;

namespace gui::render {
    void DrawLickingFlames(const FrameView &view, const Impact &impact);

    void DrawLeftArcs(const Lightning &lightning, const Impact &impact);

    void DrawDentSteam(const FrameView &view, const Impact &impact, float night);
}
