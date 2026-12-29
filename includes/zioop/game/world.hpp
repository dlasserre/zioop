#pragma once


#include "zioop/game/matrix.hpp"
#include "zioop/game/agent.hpp"
#include "zioop/game/game_command.hpp"

import std;
import zioop.core.errors;
import zioop.core.events;
import zioop.core.results;
import zioop.core.snapshots;

namespace game {

    constexpr int MAX_MONSTERS = 5;

    inline constexpr std::array<ResourceCount, MAX_MONSTERS> requirementsAgentInvocation{
        {
            {10, 5, 3 , 0},
            {30, 6, 2, 0},
            {40, 7, 3, 0},
            {50, 8, 4, 0},
            {60, 9, 5, 0}
        }
    };



    constexpr std::chrono::milliseconds commandDuration(const GameCommand command) {
        using namespace std::chrono_literals;
        switch (command) {
            case GameCommand::MOVE: return 700ms;
            case GameCommand::LOOK:
            case GameCommand::GIVE: return 300ms;
            case GameCommand::HEAL: return 1000ms;
            case GameCommand::TAKE:
            case GameCommand::ATTACK: return 500ms;
            case GameCommand::BROADCAST: return 200ms;
            case GameCommand::INVOCATION: return 1000ms;
            case GameCommand::INVENTORY:
            case GameCommand::RITUAL: return 0ms;
            case GameCommand::DROP: return 100ms;
        }
        return 0ms;
    }

    template<typename T>
    concept RemovalEvent =
        std::same_as<T, core::Event::Died> ||
        std::same_as<T, core::Event::Disconnected>;


    class World {
    public:
        static constexpr std::chrono::seconds RitualTimePerLevel{5};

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

        std::expected<core::Result, core::Error> instanciatAgent(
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

        [[nodiscard]] std::size_t countMonsters(core::ClientId clientId);
    private:

        struct AgentEntry {
            core::ClientId clientId{};
            std::weak_ptr<Agent> agent{};
        };

        [[nodiscard]] std::optional<StatusAttack> attackRefusal(const Agent& agent, const Agent& target);

        void emitUnlocked(core::Event event);

        std::optional<core::ClientId>  findOwnerUnlocked(core::AgentId agentId);

        std::queue<core::Event> m_events{};

        [[nodiscard]] Agent* findAgentUnlocked(
            core::ClientId clientId,
            core::AgentId agentId
        );

        [[nodiscard]] Agent* findAgentUnlocked(core::AgentId agentId);

        void checkVictoryUnlocked();

        void removeAgentUnlocked(Agent& agent, RemovalEvent auto event);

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
        std::unordered_map<core::AgentId, Agent> m_agents{};
        bool m_roundStarted{false};
    };
}






























