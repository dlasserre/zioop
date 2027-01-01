#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"

import std;

namespace gui::render {
    void DrawLightBeam(const FrameView &view, const Passage &passage, float night);

    void DrawPeace(const FrameView &view, const Passage &passage, float night);
}
