#pragma once

#include "zioop/game/game_command.hpp"

import std;
import zioop.core.types;

namespace game {
    class History {
    public:
        struct Entry {
            std::size_t id{};
            GameCommand type{};
            std::chrono::steady_clock::time_point at{};
            core::Position position{};
            bool success{};
            std::optional<core::AgentId> target{};
            std::optional<core::Type> resource{};
        };

        void addEntry(Entry entry);

        [[nodiscard]] std::vector<Entry> getEntries(std::size_t afterId = 0) const;

        [[nodiscard]] std::optional<Entry> getLastSuccess() const;

    private:
        static constexpr std::size_t MAX_ENTRIES = 500;

        std::size_t m_nextId{1};
        std::deque<Entry> m_entries{};
    };
}