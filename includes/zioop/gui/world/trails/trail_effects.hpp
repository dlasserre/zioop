#pragma once

#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/world/trails/trail_step.hpp"

import std;

namespace gui::world {
    void drawTrailRocks(std::span<const TrailStep> steps, const render::FrameView &view);

    void drawTrailEffects(std::span<const TrailStep> steps, const render::FrameView &view, float night);
}
