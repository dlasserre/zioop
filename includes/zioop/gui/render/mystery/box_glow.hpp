#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawSpawnLight(const FrameView &view, const scene::MysteryBox &box, Vector3 ground, Vector3 core);

    void drawIdleLight(const FrameView &view, const scene::MysteryBox &box, Vector3 ground, Vector3 core, float strength);

    void drawOpenLight(const FrameView &view, const scene::MysteryBox &box, Vector3 core, float strength);

    void drawClosingLight(const FrameView &view, const scene::MysteryBox &box, Vector3 ground, Vector3 core);

    void drawGiftLight(const FrameView &view, const scene::MysteryBox &box, const Matrix &world, Vector3 ground);

    void drawLeakingLight(const FrameView &view, const scene::MysteryBox &box, Vector3 core);
}
