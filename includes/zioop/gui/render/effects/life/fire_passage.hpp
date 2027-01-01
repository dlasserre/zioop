#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"

import std;

namespace gui::render {
    void DrawFireSmoke(const FrameView &view, const Passage &passage);

    void DrawFireFlames(const FrameView &view, const Passage &passage);

    void DrawFireSparks(const FrameView &view, const Passage &passage, float night, bool light);
}
