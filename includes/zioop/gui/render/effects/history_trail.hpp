#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/history.hpp"

import std;


namespace gui::render {
    // Dotted path of the agent up to the last action given, whose cell lights up in the given color.
    void DrawHistoryTrail(const FrameView &view, std::span<const ActionView> path, Color color);
}
