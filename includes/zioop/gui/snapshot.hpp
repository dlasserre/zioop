#pragma once

#include <raylib.h>

import std;


namespace zioop {
    inline constexpr float CELL_SIZE = 1.0f;
}

namespace gui {
    inline constexpr std::array<Vector2, 4> CELL_OFFSETS{{
        {-0.25f, -0.25f}, {0.25f, -0.25f},
        {-0.25f, 0.25f}, {0.25f, 0.25f}
    }};

    struct InventoryItem {
        int type{};
        std::size_t quantity{};
    };

    struct GiftView {
        std::size_t count{};
        std::size_t targetId{};
        int resource{};
    };

    struct AgentView {
        std::size_t x{};
        std::size_t y{};
        Vector3 position{};
        std::string action{};
        std::size_t actionCount{};
        std::size_t level{};
        std::size_t teamId{};
        std::string model{};
        int health{};
        int maxHealth{100};
        std::vector<InventoryItem> inventory;
        bool ritual{false};
        bool thinking{false};
        std::string message{};
        std::optional<int> lookDirection{};
        std::size_t lookCount{};
        std::optional<std::size_t> attackTarget{};
        std::size_t attackCount{};
        std::optional<GiftView> give;
    };

    struct ResourceView {
        int type{};
        Vector3 position{};
    };

    struct MysteryBoxView {
        std::size_t id{};
        std::size_t x{};
        std::size_t y{};
        std::size_t rarity{};
        std::optional<std::size_t> openedBy{};
        std::vector<InventoryItem> content; // What the server gave, empty while the box is closed.
    };

    struct MatrixSnapshot {
        std::size_t width{};
        std::size_t height{};
        std::map<std::size_t, AgentView> agents;
        std::vector<ResourceView> resources;
        std::vector<MysteryBoxView> boxes;
    };
}























