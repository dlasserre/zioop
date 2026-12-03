export module zioop.core.types;

import std;

export namespace core {
    enum class Type { APPLE, CAKE, MEAT, MAGIC_WATER, UNKNOWN };

    enum class Direction : std::uint16_t {
        NORTH = 0,
        SOUTH = 90,
        EAST = 180,
        WEST = 270,
    };

    enum class AgentId : std::uint64_t {};

    enum class ClientId : std::uint64_t {};

    struct InventoryResource {
        Type type{Type::UNKNOWN};
        std::size_t quantity{};
    };

    struct Position {
        std::size_t x{};
        std::size_t y{};
    };
}
