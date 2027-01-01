#pragma once

#include <raylib.h>

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    [[nodiscard]] float lookLength(std::size_t level);

    [[nodiscard]] float lookFade(float time);

    [[nodiscard]] Vector3 eyePosition(const FrameView &view, const scene::AgentMotion &motion);
}
