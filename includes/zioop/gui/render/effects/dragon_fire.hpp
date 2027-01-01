#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float fireCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float fireBreath(const scene::AgentMotion &motion);

    [[nodiscard]] int fireLevel(const scene::AgentMotion &motion);

    void drawDragonFire(const FrameView &view, float night);
}
