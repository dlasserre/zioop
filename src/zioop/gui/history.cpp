#include "zioop/gui/history.hpp"

import std;


namespace gui {
    static constexpr std::size_t MAX_ACTIONS = 100;

    ActionType ParseActionType(const std::string_view name) {
        static constexpr std::pair<std::string_view, ActionType> types[] = {
            {"MOVE", ActionType::Move}, {"LOOK", ActionType::Look}, {"TAKE", ActionType::Take},
            {"DROP", ActionType::Drop}, {"ATTACK", ActionType::Attack}, {"BROADCAST", ActionType::Broadcast},
            {"INVENTORY", ActionType::Inventory}, {"RITUAL", ActionType::Ritual},
            {"INVOCATION", ActionType::Invocation}, {"GIVE", ActionType::Give}, {"HEAL", ActionType::Heal}
        };
        for (const auto &[key, type]: types) {
            if (key == name) {
                return type;
            }
        }
        return ActionType::Unknown;
    }

    void AgentHistory::follow(const std::optional<std::size_t> agent) {
        if (agent != m_agent) {
            clear();
            m_agent = agent;
        }
    }

    void AgentHistory::clear() {
        m_actions.clear();
        m_available = false;
    }

    void AgentHistory::merge(HistoryBatch batch) {
        if (batch.agentId != m_agent) {
            return; // Late answer: another agent has been selected since.
        }
        if (batch.since == 0) {
            m_actions.clear();
        } else if (batch.since != lastId()) {
            return; // Answers a request made before a clear: it would leave a hole.
        }
        for (auto &action: batch.actions) {
            if (action.id > lastId()) {
                m_actions.push_back(std::move(action));
            }
        }
        if (m_actions.size() > MAX_ACTIONS) {
            m_actions.erase(m_actions.begin(),
                            m_actions.begin() + static_cast<std::ptrdiff_t>(m_actions.size() - MAX_ACTIONS));
        }
        m_serverNow = batch.now;
        m_receivedAt = std::chrono::steady_clock::now();
        m_available = true;
    }

    std::int64_t AgentHistory::serverNow() const {
        const auto elapsed = std::chrono::steady_clock::now() - m_receivedAt;
        return m_serverNow + std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
    }
}
