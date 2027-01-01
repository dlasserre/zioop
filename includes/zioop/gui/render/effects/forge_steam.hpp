#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float ForgeCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float ForgeStrike(const scene::AgentMotion &motion);

    [[nodiscard]] int ForgeLevel(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 ForgeTarget(const FrameView &view, const scene::AgentMotion &motion);

    void DrawForge(const FrameView &view, float night);
}
