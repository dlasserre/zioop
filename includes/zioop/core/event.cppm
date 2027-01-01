export module zioop.core.events;

import std;
export import zioop.core.types;

namespace core {
    export struct Event {

        struct Message {
            AgentId speakerId{};
            std::optional<Direction> direction{};
            std::string message{};
        };

        struct MysteryBoxSpawned {
            Position position{};
        };

        struct Died {};

        struct Disconnected{};

        struct RitualCompleted {
            std::size_t level{};
        };

        struct DeletedRottenResources {
            std::vector<Type> resources{};
        };

        AgentId agentId{};
        ClientId clientId{};

        struct Damage {
            AgentId  attackerId{};
            std::size_t health{};
        };

        struct Victory {};

        std::variant<
            Message,
            Died,
            RitualCompleted,
            DeletedRottenResources,
            Disconnected,
            Damage,
            Victory,
            MysteryBoxSpawned
        > data{};

        template<typename T>
        [[nodiscard]] bool is() const noexcept {
            return std::holds_alternative<T>(data);
        }

        template<typename T>
        [[nodiscard]] const T *getIf() const noexcept {
            return std::get_if<T>(&data);
        }
    };
}
