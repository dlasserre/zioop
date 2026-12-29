#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    // How strongly a monster burns inside, from 0 to 1: it fills its belly, then spits its fire.
    [[nodiscard]] float FireCharge(const scene::AgentMotion &motion);

    // How strongly the fire leaves its mouth, from 0 to 1.
    [[nodiscard]] float FireBreath(const scene::AgentMotion &motion);

    // From 1 (a little smoke) to 4 (the whole crest burns), 0 for the monsters without fire.
    [[nodiscard]] int FireLevel(const scene::AgentMotion &motion);

    // One picture of the filmed fire, stretched from its foot along any direction, turned toward the camera.
    // Only between beginFlames and endFlames of the terrain.
    void DrawFlame(const FrameView &view, const Texture2D &film, Vector3 foot, Vector3 along, float width, int seed,
                   float strength);

    // Smoke, burning crest and fire breath of the monsters that carry fire points.
    void DrawDragonFire(const FrameView &view, float night);
}
