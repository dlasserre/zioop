export module zioop.core.snapshots;

import std;

export import zioop.core.types;

#include "zioop/game/resource.hpp"

namespace core {
    export struct ResourceSnapshot {
        Position position{};
        std::size_t subCell{};
        Type type{};
        game::Clock::time_point expiresAt{};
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
    };

    export struct MatrixSnapshot {
        std::size_t sizeX{};
        std::size_t sizeY{};
        std::vector<ResourceSnapshot> resources{};
        std::vector<AgentSnapshot> agents{};
        std::unordered_map<ClientId, std::string> models{};
    };
}
















