#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"

import std;

namespace gui::render {
    void drawShock(const FrameView &view, const Impact &impact, bool light);

    void drawFlash(const FrameView &view, const Impact &impact, bool light);

    void drawSlashes(const FrameView &view, const Impact &impact, bool light);
}
