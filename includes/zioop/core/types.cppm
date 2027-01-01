export module zioop.core.types;

import std;

export namespace core {
    enum class Type : std::uint8_t { APPLE, CAKE, MEAT, MAGIC_WATER, COUNT};

    enum class BoxId : std::uint64_t {};

    enum class BoxType : std::uint8_t {COMMON, RARE, LEGENDARY};

    enum class GameCommand {
        MOVE, LOOK, TAKE, INVENTORY, RITUAL, ATTACK, INVOCATION, BROADCAST, GIVE, HEAL, DROP
    };

    enum class Direction : std::uint16_t {
        NORTH = 0,
        SOUTH = 90,
        EAST  = 180,
        WEST  = 270,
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
