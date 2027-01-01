#pragma once

#include "zioop/gui/ui/agent/agent_marker.hpp"
#include "zioop/gui/ui/typography.hpp"

import std;

namespace gui::ui {
    void DrawThoughts(const render::FrameView &view, const Typography &typography, const AgentMarkers &marks,
                      std::span<const Rectangle> messages, std::optional<std::size_t> awayRight);
}
