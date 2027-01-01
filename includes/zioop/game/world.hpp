#pragma once

#include "agent_registry.hpp"
#include "zioop/game/matrix.hpp"
#include "zioop/game/agent.hpp"
#include "zioop/game/rules.hpp"

import std;
import zioop.core.errors;
import zioop.core.events;
import zioop.core.results;
import zioop.core.snapshots;

namespace game {

    class World {
    public:
        struct InitPlacement {
            core::AgentId agentId{};
            core::Position position{};
        };

        std::vector<core::Event> drainEvents();

        explicit World(Matrix matrix);

        void tick(std::chrono::steady_clock::time_point now);

        [[nodiscard]]
        std::expected<core::Result, core::Error> initClient(
            core::ClientId clientId
        );

        std::expected<core::Result, core::Error> instantiateAgent(
            core::ClientId clientId,
            core::AgentId agentId
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> move(
            core::ClientId clientId,
            core::AgentId agentId,
            core::Direction direction
        );

        [[nodiscard]]
        std::optional<std::chrono::steady_clock::time_point> reserve(
            core::ClientId clientId,
            core::AgentId agentId,
            GameCommand command
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> broadcast(
            core::ClientId clientId,
            core::AgentId agentId,
            const std::string &message
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> look(
            core::ClientId clientId,
            core::AgentId agentId,
            core::Direction direction
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> take(
            core::ClientId clientId,
            core::AgentId agentId,
            core::Type type
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> give(
            core::ClientId clientId,
            core::AgentId agentId,
            core::Type type,
            core::AgentId targetId
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> inventory(
            core::ClientId clientId,
            core::AgentId agentId
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> drop(
            core::ClientId clientId,
            core::AgentId agentId,
            const std::vector<core::InventoryResource> &resources
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> ritual(
            core::ClientId clientId,
            core::AgentId agentId
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> attack(
            core::ClientId clientId,
            core::AgentId agentId,
            core::AgentId targetId
        );

        [[nodiscard]]
        std::expected<core::Result, core::Error> heal(
            core::ClientId clientId,
            core::AgentId agentId
        );

        std::optional<core::ClientId>  getAgentClientId(core::AgentId agentId);

        [[nodiscard]] core::MatrixSnapshot getMatrix();

        [[nodiscard]] std::expected<core::HistorySnapshot, core::Error> getHistory(
            core::AgentId agentId,
            std::size_t afterId
        );

        void removeClientAgent(core::ClientId clientId);
    private:

        [[nodiscard]] std::optional<StatusAttack> attackRefusal(const Agent& agent, const Agent& target);

        void emitUnlocked(core::Event event);

        std::queue<core::Event> m_events{};

        void checkVictoryUnlocked();

        template <typename F>
        auto withAgent(
            core::ClientId clientId,
            core::AgentId agentId,
            F&& f
        );

        template <typename F>
        std::expected<core::Result, core::Error> recordAction(
            core::ClientId clientId,
            core::AgentId agentId,
            History::Entry entry,
            F&& action
        );

        std::optional<InitPlacement> placeAgent(core::ClientId clientId);

        mutable std::mutex m_stateMutex{};
        Matrix m_matrix;
        AgentRegistry m_agentRegistry;
        bool m_roundStarted{false};
    };
}






























