#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float stormCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float stormStrike(const scene::AgentMotion &motion);

    [[nodiscard]] int stormLevel(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 stormTarget(const FrameView &view, const scene::AgentMotion &motion);

    void drawStorm(const FrameView &view, float night);
}
