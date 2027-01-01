#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    void drawLifeEffects(const FrameView &view, float night);

    [[nodiscard]] std::generator<PointLight> lifeLights(const FrameView &view, float night);

    [[nodiscard]] std::vector<GroundMark> groundMarks(const FrameView &view);
}
