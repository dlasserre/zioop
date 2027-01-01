#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float FireCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float FireBreath(const scene::AgentMotion &motion);

    [[nodiscard]] int FireLevel(const scene::AgentMotion &motion);

    void DrawDragonFire(const FrameView &view, float night);
}
