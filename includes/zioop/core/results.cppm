export module zioop.core.results;

import std;
export import zioop.core.types;
import zioop.core.errors;

namespace core {
    export struct Result {
        enum class RitualStartResult {
            Started,
            AlreadyInProgress,
            NotEnoughResources
        };

        enum class AttackStatus {
            Killed,
            RitualInProgress,
            TargetNotFound,
            SameOwner,
            TooFar,
            TargetTooStrong,
            Damaged,
            AlreadyKilled
        };

        enum class GiveStatus {
            Given,
            ResourceNotFound,
            TargetNotFound,
            CantGiveYourself,
            TargetTooFar,
            Failed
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
                case AttackStatus::AlreadyKilled:
                    return "Already killed";
                case AttackStatus::RitualInProgress:
                    return "Ritual already in progress";
                case AttackStatus::SameOwner:
                    return "Cannot attack your own agent";
                case AttackStatus::TargetNotFound:
                    return "Target not found";
                case AttackStatus::TargetTooStrong:
                    return "Target is too strong";
                case AttackStatus::TooFar:
                    return "Target is too far";
                default: ;
            }

            return "Unknown attack result";
        }
    };
}
