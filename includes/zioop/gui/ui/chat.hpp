#pragma once

#include <raylib.h>

#include "zioop/gui/scene/snapshot.hpp"
#include "zioop/gui/ui/typography.hpp"
#include "zioop/gui/ui/model_bar.hpp"

import std;


namespace gui::ui {
    inline constexpr float ChatPanelWidth = 340.0f;

    class ChatPanel {
    public:
        void record(const scene::MatrixSnapshot &previous, const scene::MatrixSnapshot &next);

        void toggle() { m_visible = !m_visible; }

        [[nodiscard]] bool visible() const { return m_visible; }

        bool update(const Typography &typography, Vector2 mouse, float wheel);

        void draw(const Typography &typography, const ModelRoster &roster) const;

        [[nodiscard]] bool contains(Vector2 point) const;

    private:
        struct Entry {
            std::size_t agentId{};
            std::string model{};
            std::string message{};
            double at{};
            bool live{true};
            std::vector<std::string> lines{};

            [[nodiscard]] float height() const;
        };

        [[nodiscard]] float contentHeight() const;

        std::deque<Entry> m_entries{};
        float m_offset{};
        bool m_visible{false};
    };
}
