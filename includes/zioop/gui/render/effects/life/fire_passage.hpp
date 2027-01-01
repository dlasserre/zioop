#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"

import std;

namespace gui::render {
    void drawFireSmoke(const FrameView &view, const Passage &passage);

    void drawFireFlames(const FrameView &view, const Passage &passage);

    void drawFireSparks(const FrameView &view, const Passage &passage, float night, bool light);
}
