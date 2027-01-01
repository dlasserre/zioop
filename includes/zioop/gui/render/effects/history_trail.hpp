#pragma once

#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/scene/history.hpp"

import std;


namespace gui::render {
    void drawHistoryTrail(const FrameView &view, std::span<const scene::ActionView> path, Color color);
}
