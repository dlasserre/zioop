#pragma once

#include "zioop/gui/frame_view.hpp"

import std;


namespace gui::render {
    // Fire, lightning and light around the monsters that appear or vanish.
    void DrawLifeEffects(const FrameView &view, float night);

    // The light that these effects cast around them.
    [[nodiscard]] std::generator<PointLight> LifeLights(const FrameView &view, float night);

    // What a fallen monster leaves on the ground for a few seconds.
    [[nodiscard]] std::vector<GroundMark> GroundMarks(const FrameView &view);
}
