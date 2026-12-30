#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    constexpr Color LanternGold{255, 190, 90, 255};
    constexpr Color LanternPink{255, 95, 185, 255};

    // How much light a lantern gathers before its blow, from 0 to 1.
    [[nodiscard]] float LanternCharge(const scene::AgentMotion &motion);

    // How strongly the lights hit the target, from 0 to 1.
    [[nodiscard]] float LanternStrike(const scene::AgentMotion &motion);

    // Where the lights land.
    [[nodiscard]] Vector3 LanternTarget(const FrameView &view, const scene::AgentMotion &motion);

    // From 1 (one small flame) to 4 (a whole feast), 0 for the monsters without a lantern.
    [[nodiscard]] int LanternLevel(const scene::AgentMotion &motion);

    // Halos, fireflies and flying lights of the lanterns.
    void DrawLantern(const FrameView &view, float night);
}
