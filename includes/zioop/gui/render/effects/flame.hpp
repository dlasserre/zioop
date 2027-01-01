#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawFlame(const FrameView &view, const Texture2D &film, Vector3 foot, Vector3 along, float width, int seed,
                   float strength);
}
