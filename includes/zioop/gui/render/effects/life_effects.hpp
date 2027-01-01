#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    void DrawLifeEffects(const FrameView &view, float night);

    [[nodiscard]] std::generator<PointLight> LifeLights(const FrameView &view, float night);

    [[nodiscard]] std::vector<GroundMark> GroundMarks(const FrameView &view);
}
