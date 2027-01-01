#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"

import std;

namespace gui::render {
    void drawForgeSteam(const FrameView &view, const Passage &passage, float night);

    void drawForgeSparks(const FrameView &view, const Passage &passage, float night, bool light);
}
