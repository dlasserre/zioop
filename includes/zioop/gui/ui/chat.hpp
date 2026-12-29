#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/typography.hpp"
#include "zioop/gui/ui/model_bar.hpp"

import std;


namespace gui::ui {
    inline constexpr float ChatPanelWidth = 340.0f;

    // What the monsters said, threaded on a gold line at the right of the screen.
    class ChatPanel {
    public:
        void record(const MatrixSnapshot &previous, const MatrixSnapshot &next);

        void toggle() { m_visible = !m_visible; }

        [[nodiscard]] bool visible() const { return m_visible; }

        // Scrolls with the wheel. Returns true when the wheel was used here.
        bool update(const Typography &typography, Vector2 mouse, float wheel);

        void draw(const Typography &typography, const ModelRoster &roster) const;

        // The part of the screen that has messages: the scene stays reachable above them.
        [[nodiscard]] bool contains(Vector2 point) const;

    private:
        struct Entry {
            std::size_t agentId{};
            std::string model{};
            std::string message{};
            double at{};
            bool live{true};
            std::vector<std::string> lines{}; // Filled the first time the panel is shown.

            [[nodiscard]] float height() const;
        };

        [[nodiscard]] float contentHeight() const;

        std::deque<Entry> m_entries{};
        float m_offset{};
        bool m_visible{false};
    };
}
