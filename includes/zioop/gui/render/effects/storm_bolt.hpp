#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float StormCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float StormStrike(const scene::AgentMotion &motion);

    [[nodiscard]] int StormLevel(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 StormTarget(const FrameView &view, const scene::AgentMotion &motion);

    void DrawStorm(const FrameView &view, float night);
}
