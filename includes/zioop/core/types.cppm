export module zioop.core.types;

import std;

export namespace core {
    enum class Type : std::uint8_t { Apple, Cake, Meat, MagicWater, Count};

    enum class BoxId : std::uint64_t {};

    enum class BoxType : std::uint8_t {Common, Rare, Legendary};

    enum class GameCommand {
        Move, Look, Take, Inventory, Ritual, Attack, Invocation, Broadcast, Give, Heal, Drop
    };

    enum class Direction : std::uint16_t {
        North = 0,
        South = 90,
        East  = 180,
        West  = 270,
    };

    enum class ClientId : std::uint64_t {};

    enum class AgentId : std::uint64_t {};

    enum class RequestId : std::uint64_t {};

    struct InventoryResource {
        Type type{};
        std::size_t quantity{};
    };

    struct Position {
        std::size_t x{};
        std::size_t y{};
    };
}
