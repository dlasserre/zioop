#pragma once

#include <raylib.h>

#include "zioop/gui/scene/snapshot.hpp"

import std;


namespace gui::scene {
    struct MysteryBox {
        enum class Clip : std::size_t { Spawn, Idle, Open, OpenIdle, Give, Despawn, Count };

        static constexpr float FlightTime = 1.25f;

        std::size_t id{};
        Vector2 cell{};
        std::size_t rarity{};
        float facing{};
        Clip clip{Clip::Spawn};
        float age{};
        Clip previous{Clip::Spawn};
        float previousAge{};
        bool gone{false};
        float turning{};

        std::optional<std::size_t> opener;
        std::vector<int> gifts;
        float giving{-1.0f};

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
