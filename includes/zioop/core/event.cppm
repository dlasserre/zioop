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

        std::variant<
            Message,
            Died,
            RitualCompleted,
            DeletedRottenResources,
            Disconnected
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
