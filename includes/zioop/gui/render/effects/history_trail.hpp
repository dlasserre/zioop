#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/history.hpp"

import std;


namespace gui::render {
    void DrawHistoryTrail(const FrameView &view, std::span<const ActionView> path, Color color);
}
