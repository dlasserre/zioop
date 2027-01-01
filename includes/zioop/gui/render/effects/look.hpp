#pragma once

#include <raylib.h>

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    [[nodiscard]] float LookLength(std::size_t level);

    [[nodiscard]] float LookFade(float time);

    [[nodiscard]] Vector3 EyePosition(const FrameView &view, const scene::AgentMotion &motion);
}
