#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float FireCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float FireBreath(const scene::AgentMotion &motion);

    [[nodiscard]] int FireLevel(const scene::AgentMotion &motion);

    void DrawFlame(const FrameView &view, const Texture2D &film, Vector3 foot, Vector3 along, float width, int seed,
                   float strength);

    void DrawDragonFire(const FrameView &view, float night);
}
