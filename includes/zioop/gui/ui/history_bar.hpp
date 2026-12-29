#pragma once

#include <raylib.h>

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/history.hpp"
#include "zioop/gui/typography.hpp"
#include "zioop/gui/ui/model_bar.hpp"

import std;


namespace gui::ui {
    [[nodiscard]] Color ActionColor(ActionType type);

    // The timeline of the selected agent, at the bottom of the screen.
    class HistoryBar {
    public:
        // Places the actions for this frame. While the mouse is over the bar, its content stands still.
        void update(const AgentHistory &history, float rightEdge, Vector2 mouse);

        void draw(const FrameView &view, const Typography &typography, const ModelRoster &roster) const;

        [[nodiscard]] bool contains(Vector2 point) const;

        // The actions that led to the hovered one, which comes last. Empty when nothing is hovered.
        [[nodiscard]] std::span<const ActionView> hoveredPath() const;

    private:
        // Consecutive moves, looks or inventory checks share one icon.
        struct Group {
            std::size_t first{};
            std::size_t last{};
            float x{};
            float width{};

            [[nodiscard]] float center() const { return x + width * 0.5f; }

            [[nodiscard]] std::size_t count() const { return last - first + 1; }
        };

        void layout();

        void drawGroup(const FrameView &view, const Typography &typography, const ModelRoster &roster,
                       const Group &group) const;

        void drawTooltip(const Typography &typography, const Group &group) const;

        std::optional<std::size_t> m_agent{};
        std::vector<ActionView> m_actions{};
        std::vector<Group> m_groups{}; // Newest first.
        std::optional<std::size_t> m_hovered{};
        std::int64_t m_now{};
        std::int64_t m_frozenAt{};
        Rectangle m_bounds{};
        bool m_visible{false};
        bool m_frozen{false};
    };
}
