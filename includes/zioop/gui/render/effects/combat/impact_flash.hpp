#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"

import std;

namespace gui::render {
    void DrawShock(const FrameView &view, const Impact &impact, bool light);

    void DrawFlash(const FrameView &view, const Impact &impact, bool light);

    void DrawSlashes(const FrameView &view, const Impact &impact, bool light);
}
