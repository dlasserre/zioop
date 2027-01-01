#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    constexpr Color LanternGold{255, 190, 90, 255};
    constexpr Color LanternPink{255, 95, 185, 255};

    [[nodiscard]] float lanternCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float lanternStrike(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 lanternTarget(const FrameView &view, const scene::AgentMotion &motion);

    [[nodiscard]] int lanternLevel(const scene::AgentMotion &motion);

    void drawLantern(const FrameView &view, float night);
}
