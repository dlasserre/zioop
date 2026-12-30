#pragma once

#include "zioop/gui/frame_view.hpp"

import std;


namespace gui::render {
    // Blows, healing and calls: what flies around the monsters while they fight.
    void DrawCombatEffects(const FrameView &view, float night);

    // The light that these effects cast around them.
    [[nodiscard]] std::generator<PointLight> CombatLights(const FrameView &view, float night);
}
