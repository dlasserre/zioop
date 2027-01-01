#pragma once

#include "zioop/gui/ui/agent/agent_marker.hpp"
#include "zioop/gui/ui/agent/speech.hpp"

import std;

namespace gui::ui {
    struct CardPlace {
        Rectangle bounds;
        bool onRight;
        bool above;
    };

    struct SelectedAgent {
        std::size_t id;
        const scene::AgentView &agent;
        Color color;
        AgentMarker mark;
    };

    [[nodiscard]] std::optional<CardPlace> PlaceCard(const AgentMarker &mark, float rightEdge);

    void DrawSelectedCard(const render::FrameView &view, const Typography &typography, const SelectedAgent &selected,
                          const CardPlace &card, const Speech &speech);
}
