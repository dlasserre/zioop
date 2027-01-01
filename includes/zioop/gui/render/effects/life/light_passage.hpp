#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"

import std;

namespace gui::render {
    void drawLightBeam(const FrameView &view, const Passage &passage, float night);

    void drawPeace(const FrameView &view, const Passage &passage, float night);
}
