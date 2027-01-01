#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawSpawnLight(const FrameView &view, const scene::MysteryBox &box, Vector3 ground, Vector3 core);

    void DrawIdleLight(const FrameView &view, const scene::MysteryBox &box, Vector3 ground, Vector3 core, float strength);

    void DrawOpenLight(const FrameView &view, const scene::MysteryBox &box, Vector3 core, float strength);

    void DrawClosingLight(const FrameView &view, const scene::MysteryBox &box, Vector3 ground, Vector3 core);

    void DrawGiftLight(const FrameView &view, const scene::MysteryBox &box, const Matrix &world, Vector3 ground);

    void DrawLeakingLight(const FrameView &view, const scene::MysteryBox &box, Vector3 core);
}
