#pragma once

import std;


namespace gui::scene {
    enum class ActionType {
        Move, Look, Take, Drop, Attack, Broadcast, Inventory, Ritual, Invocation, Give, Heal, Unknown
    };

    [[nodiscard]] ActionType ParseActionType(std::string_view name);

    struct ActionView {
        std::size_t id{};
        ActionType type{ActionType::Unknown};
        std::string name{};
        std::int64_t at{};
        std::size_t x{};
        std::size_t y{};
        bool success{true};
        std::optional<std::size_t> targetId{};
        std::optional<int> resource{};
        std::optional<int> direction{};
        std::string message{};
    };

    struct HistoryBatch {
        std::size_t agentId{};
        std::size_t since{};
        std::int64_t now{};
        std::vector<ActionView> actions;
    };

    class AgentHistory {
    public:
        void follow(std::optional<std::size_t> agent);

        void merge(HistoryBatch batch);

        void clear();

        [[nodiscard]] std::optional<std::size_t> agent() const { return m_agent; }

        [[nodiscard]] std::size_t lastId() const { return m_actions.empty() ? 0 : m_actions.back().id; }

        [[nodiscard]] bool available() const { return m_available; }

        [[nodiscard]] const std::vector<ActionView> &actions() const { return m_actions; }

        [[nodiscard]] std::int64_t serverNow() const;

    private:
        std::optional<std::size_t> m_agent{};
        std::vector<ActionView> m_actions{};
        std::int64_t m_serverNow{};
        std::chrono::steady_clock::time_point m_receivedAt{};
        bool m_available{false};
    };
}
