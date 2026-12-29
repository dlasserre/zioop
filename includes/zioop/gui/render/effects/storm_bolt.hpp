#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    // How full of lightning a monster is, from 0 to 1: it fills its antennae, then strikes.
    [[nodiscard]] float StormCharge(const scene::AgentMotion &motion);

    // How bright its strike is, from 0 to 1.
    [[nodiscard]] float StormStrike(const scene::AgentMotion &motion);

    // From 1 (a few sparks) to 4 (arcs all over the back), 0 for the monsters without lightning.
    [[nodiscard]] int StormLevel(const scene::AgentMotion &motion);

    // Where the strike lands: on the last target of the monster, or straight ahead without one.
    [[nodiscard]] Vector3 StormTarget(const FrameView &view, const scene::AgentMotion &motion);

    // Sparks, arcs and strike of the monsters that carry bolt points.
    void DrawStorm(const FrameView &view, float night);
}
