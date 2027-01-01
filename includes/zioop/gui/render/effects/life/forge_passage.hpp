#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"

import std;

namespace gui::render {
    void DrawForgeSteam(const FrameView &view, const Passage &passage, float night);

    void DrawForgeSparks(const FrameView &view, const Passage &passage, float night, bool light);
}
