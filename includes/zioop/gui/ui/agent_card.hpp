#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/typography.hpp"
#include "zioop/gui/ui/model_bar.hpp"

import std;


namespace gui::ui {
    [[nodiscard]] std::optional<std::size_t> PickAgent(const FrameView &view, Vector2 mouse);

    // Badges over the monsters, what they say, and the card of the selected one.
    class AgentCards {
    public:
        void draw(const FrameView &view, const Typography &typography, const ModelRoster &roster, float rightEdge);

    private:
        // Where each speaking monster has its message, kept from frame to frame so that it does not jump.
        std::map<std::size_t, std::size_t> m_places{};
    };
}
