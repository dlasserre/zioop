#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"

import std;


namespace gui::scene {
    // One box of the board, with the movement it plays now.
    struct MysteryBox {
        enum class Clip : std::size_t { Spawn, Idle, Open, OpenIdle, Give, Despawn, Count };

        static constexpr float FlightTime = 1.25f; // From the bottom of the box to the hands of the monster.

        std::size_t id{};
        Vector2 cell{};
        std::size_t rarity{};   // 0: common, 1: rare, 2: legendary.
        float facing{};         // Degrees: the box looks at the monster that opens it.
        Clip clip{Clip::Spawn};
        float age{};            // Seconds since the clip began.
        Clip previous{Clip::Spawn};
        float previousAge{};    // Where the last movement stopped.
        bool gone{false};       // The server has removed it.
        float turning{};

        std::optional<std::size_t> opener;
        std::vector<int> gifts; // One entry for each thing that the server gave, never more, never less.
        float giving{-1.0f};    // Seconds since the first gift left, negative before.

        // Seconds since this gift left. They leave one after the other.
        [[nodiscard]] float giftAge(std::size_t gift) const;

        [[nodiscard]] float givingTime() const;
    };

    class MysteryBoxes {
    public:
        void apply(const MatrixSnapshot &previous, const MatrixSnapshot &next);

        void update(float deltaTime);

        [[nodiscard]] const std::vector<MysteryBox> &all() const { return m_boxes; }

    private:
        std::vector<MysteryBox> m_boxes;
    };
}
