#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    void drawCombatEffects(const FrameView &view, float night);

    [[nodiscard]] std::generator<PointLight> combatLights(const FrameView &view, float night);
}
