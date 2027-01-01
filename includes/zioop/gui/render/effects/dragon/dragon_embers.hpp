#pragma once

#include "zioop/gui/render/effects/dragon/dragon.hpp"
#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawDragonSmoke(const FrameView &view, const Dragon &dragon);

    void DrawDragonEmbers(const FrameView &view, const Dragon &dragon, float night);
}
