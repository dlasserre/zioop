#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    // How hot the forge of a golem is, from 0 to 1: it heats its fist, then strikes.
    [[nodiscard]] float ForgeCharge(const scene::AgentMotion &motion);

    // How bright its blow is, from 0 to 1.
    [[nodiscard]] float ForgeStrike(const scene::AgentMotion &motion);

    // From 1 (a kettle) to 4 (a whole forge), 0 for the monsters without a forge.
    [[nodiscard]] int ForgeLevel(const scene::AgentMotion &motion);

    // Where the blow lands: on the last target of the golem, or straight ahead without one.
    [[nodiscard]] Vector3 ForgeTarget(const FrameView &view, const scene::AgentMotion &motion);

    // One soft cloud of steam. Only with BLEND_ALPHA_PREMULTIPLY.
    void DrawSteam(const FrameView &view, Vector3 position, float size, float strength, float night);

    // A spark of hot metal, stretched along its way. Drawn twice: first a deep orange that shows by day, then the light.
    void DrawHotSpark(const FrameView &view, Vector3 position, Vector3 speed, float width, float strength, bool light);

    // Steam, embers and fiery blow of the golems.
    void DrawForge(const FrameView &view, float night);
}
