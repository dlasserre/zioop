#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::ui {
    struct AgentMarker {
        Vector2 head;
        Vector2 body;
        Vector2 badge;
        float radius;
        float depth;
    };

    using AgentMarkers = std::map<std::size_t, AgentMarker>;

    [[nodiscard]] std::optional<AgentMarker> ProjectAgent(const render::FrameView &view, std::size_t id, const scene::AgentView &agent);

    [[nodiscard]] std::optional<std::size_t> PickAgent(const render::FrameView &view, Vector2 mouse);
}
