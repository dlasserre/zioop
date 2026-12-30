export module zioop.core.results;

import std;
export import zioop.core.types;
import zioop.core.errors;

namespace core {
    export struct Result {
        enum class RitualStartResult {
            STARTED,
            ALREADY_IN_PROGRESS,
            NOT_ENOUGH_RESOURCES
        };

        enum class AttackStatus {
            KILLED,
            RITUAL_IN_PROGRESS,
            TARGET_NOT_FOUND,
            SAME_OWNER,
            TOO_FAR,
            TARGET_TOO_STRONG,
            DAMAGED,
            ALREADY_KILLED
        };

        enum class GiveStatus {
            GIVEN,
            RESOURCE_NOT_FOUND,
            TARGET_NOT_FOUND,
            CANT_GIVE_YOURSELF,
            TARGET_TO_FAR,
            FAILED
        };

        struct Broadcast {
            const std::string_view status = "OK";
        };

        struct Attack {
            AgentId targetId;
            AttackStatus status;
        };

        struct Error {
            ErrorCode errorCode{};
            std::string message{};
        };

        struct Give {
            AgentId targetId;
            GiveStatus status;
            Type resourceType;
        };

        struct Invocation {
            AgentId spawnedAgentId{};
            std::optional<Position> position{};
        };

        struct ObservedResource {
            Type type;
        };

        struct ObservedAgent {
            AgentId id{};
            std::size_t level{};
            std::size_t health{};
        };

        struct Heal {
            bool success{false};
        };

        struct ObservedCell {
            Position position{};
            std::vector<ObservedResource> resources{};
            std::vector<ObservedAgent> agents{};
        };

        struct Look {
            std::vector<ObservedCell> cells{};
        };

        struct Move {
            std::optional<Position> position{};
        };

        struct Hello {
            Position position;
        };

        struct Inventory {
            std::vector<InventoryResource> inventory{};
        };

        struct Taken {
            bool taken{false};
            std::vector<InventoryResource> inventory{};
        };

        struct Ritual {
            RitualStartResult result;
        };

        struct Dropped {
            bool success{false};
        };

        AgentId agentId{};

        std::variant<
            Attack,
            Error,
            Give,
            Invocation,
            ObservedResource,
            ObservedAgent,
            Heal,
            Broadcast,
            Hello,
            Inventory,
            Taken,
            Ritual,
            Move,
            Look,
            Dropped
        > data{};

        static constexpr std::string_view attackStatusErrorMessage(const AttackStatus status) {
            switch (status) {
                case AttackStatus::ALREADY_KILLED:
                    return "Already killed";
                case AttackStatus::RITUAL_IN_PROGRESS:
                    return "Ritual already in progress";
                case AttackStatus::SAME_OWNER:
                    return "Cannot attack your own agent";
                case AttackStatus::TARGET_NOT_FOUND:
                    return "Target not found";
                case AttackStatus::TARGET_TOO_STRONG:
                    return "Target is too strong";
                case AttackStatus::TOO_FAR:
                    return "Target is too far";
                default: ;
            }

            return "Unknown attack result";
        }
    };
}
