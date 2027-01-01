export module zioop.core.snapshots;
#include "zioop/game/agent.hpp"
#include "zioop/game/resource.hpp"

import std;

export import zioop.core.types;

namespace core {
    struct GiveSnapshot {
        std::size_t counter{};
        Type type{};
        AgentId targetId{};
    };

    export struct ResourceSnapshot {
        Position position{};
        std::size_t subCell{};
        Type type{};
        game::Clock::time_point expiresAt{};
    };

    export struct BoxSnapshot {
        BoxId id{};
        Position position{};
        BoxType type{};
    };

    export struct AgentSnapshot {
        AgentId agentId{};
        ClientId teamId{0};
        std::size_t health{0};
        std::size_t level{1};
        Position position{};
        std::size_t subCell{};
        std::vector<InventoryResource> inventory{};
        std::optional<std::string> message{};
        bool ritual{false};
        std::optional<Direction> lookDirection{};
        std::size_t lookCount{0};
        std::optional<AgentId> attackTarget{};
        std::size_t attackCount{0};
        std::string model{};
        game::Agent::GivenCounter give{};
        std::optional<GameCommand> action{};
        std::size_t actionCount{0};
    };

    export struct MatrixSnapshot {
        std::size_t sizeX{};
        std::size_t sizeY{};
        std::vector<ResourceSnapshot> resources{};
        std::vector<AgentSnapshot> agents{};
        std::vector<BoxSnapshot> boxes{};
        std::unordered_map<ClientId, std::string> models{};
    };

    export struct HistoryEntrySnapshot {
        std::size_t id{};
        GameCommand type{};
        std::chrono::steady_clock::time_point at{};
        Position position{};
        bool success{};
        std::optional<AgentId> target{};
        std::optional<Type> resource{};
    };

    export struct HistorySnapshot {
        AgentId agentId{};
        std::chrono::steady_clock::time_point now{};
        std::vector<HistoryEntrySnapshot> entries{};
    };
}
















