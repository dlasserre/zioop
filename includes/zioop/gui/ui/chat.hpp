#pragma once

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/typography.hpp"

import std;


namespace gui::ui {
    struct ChatEntry {
        std::size_t agentId{};
        std::size_t x{};
        std::size_t y{};
        std::string time{};
        std::string message{};
    };

    class ChatLog {
    public:
        void record(const MatrixSnapshot &previous, const MatrixSnapshot &next);

        [[nodiscard]] const std::deque<ChatEntry> &entries() const {
            return m_entries;
        }

    private:
        std::deque<ChatEntry> m_entries{};
    };

    inline constexpr float ChatPanelWidth = 340.0f;

    void DrawChatPanel(const Typography &typography, const ChatLog &chat);
}
