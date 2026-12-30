#pragma once

#include "zioop/game/agent.hpp"

import std;

namespace game {
    class AgentRegistry {
    public:
        [[nodiscard]] Agent& addAgent(Agent agent);

        [[nodiscard]] Agent* getAgent(core::AgentId agentId);

        [[nodiscard]] Agent* getAgent(core::AgentId agentId, core::ClientId clientId);

        [[nodiscard]] auto getAgents() noexcept {
            return m_agents | std::views::values;
        }

        [[nodiscard]] auto getAgents(const core::ClientId clientId) {
            return m_agents
                | std::views::values
                | std::views::filter([clientId](const auto& agent) {
                    return agent.getClientId() == clientId;
                });
        }

        void removeAgent(core::AgentId agentId);

        void removeAgents(core::ClientId clientId);

    private:
        std::unordered_map<core::AgentId, Agent> m_agents{};
    };
}
