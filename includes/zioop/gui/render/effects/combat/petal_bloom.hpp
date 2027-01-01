#pragma once

#include "zioop/gui/render/effects/combat/impact.hpp"

import std;

namespace gui::render {
    void DrawBloom(const FrameView &view, const Impact &impact, bool light);

    void DrawPollen(const FrameView &view, const Impact &impact);
}
