#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    void DrawCombatEffects(const FrameView &view, float night);

    [[nodiscard]] std::generator<PointLight> CombatLights(const FrameView &view, float night);
}
