#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    constexpr Color LanternGold{255, 190, 90, 255};
    constexpr Color LanternPink{255, 95, 185, 255};

    [[nodiscard]] float LanternCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float LanternStrike(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 LanternTarget(const FrameView &view, const scene::AgentMotion &motion);

    [[nodiscard]] int LanternLevel(const scene::AgentMotion &motion);

    void DrawLantern(const FrameView &view, float night);
}
