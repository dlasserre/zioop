#include "zioop/game/agent_registry.hpp"

namespace game {
    Agent &AgentRegistry::addAgent(Agent agent) {
        const auto agentId = agent.getId();
        return m_agents.try_emplace(agentId, std::move(agent)).first->second;
    }

    void AgentRegistry::removeAgent(const core::AgentId agentId) {
        m_agents.erase(agentId);
    }

    Agent *AgentRegistry::getAgent(const core::AgentId agentId, const core::ClientId clientId) {
        if (auto* agent = getAgent(agentId); agent && agent->getClientId() == clientId) {
            return agent;
        }
        return nullptr;
    }

    void AgentRegistry::removeAgents(const core::ClientId clientId) {
        std::erase_if(m_agents, [clientId](const auto &agent) {
            return agent.second.getClientId() == clientId;
        });
    }

    Agent* AgentRegistry::getAgent(const core::AgentId agentId)  {
        const auto it = m_agents.find(agentId);
        if (it == m_agents.end()) {
            return nullptr;
        }

        return &it->second;
    }
}
