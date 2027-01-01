#pragma once

#include "zioop/gui/render/effects/dragon/dragon.hpp"
#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawBurningBody(const FrameView &view, const Dragon &dragon);

    void drawBreath(const FrameView &view, const Dragon &dragon);
}
