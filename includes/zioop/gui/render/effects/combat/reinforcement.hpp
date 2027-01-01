#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void DrawCall(const FrameView &view, const scene::Call &call, bool light);
}
