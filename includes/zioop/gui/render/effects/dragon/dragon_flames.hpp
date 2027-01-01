#pragma once

#include "zioop/gui/render/effects/dragon/dragon.hpp"
#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawBurningBody(const FrameView &view, const Dragon &dragon);

    void DrawBreath(const FrameView &view, const Dragon &dragon);
}
