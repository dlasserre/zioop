#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float forgeCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float forgeStrike(const scene::AgentMotion &motion);

    [[nodiscard]] int forgeLevel(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 forgeTarget(const FrameView &view, const scene::AgentMotion &motion);

    void drawForge(const FrameView &view, float night);
}
