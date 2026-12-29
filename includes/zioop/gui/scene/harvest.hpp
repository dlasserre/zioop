#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"

import std;


namespace gui::scene {
    // One apple, cake, piece of meat or flask shown on a harvest spot.
    struct HarvestItem {
        static constexpr float GrowTime = 1.1f;
        static constexpr float LeaveTime = 0.55f;

        bool present{false};
        float age{0.0f};
        float leaving{-1.0f}; // Seconds since something took it, negative while it is there.
        std::optional<std::size_t> taker;

        [[nodiscard]] bool visible() const { return present || leaving >= 0.0f; }
    };

    // What one cell offers. The server only knows the items; the spot that carries them is decoration.
    struct HarvestSpot {
        static constexpr std::size_t Types = 4;

        int kind{-1};      // Resource type the spot is made for, -1 while the cell never had any.
        int wantedKind{-1};
        float growth{1.0f};
        std::array<std::vector<HarvestItem>, Types> items;

        [[nodiscard]] std::size_t count(int type) const;
    };

    class Harvest {
    public:
        void apply(const MatrixSnapshot &previous, const MatrixSnapshot &next);

        void update(float deltaTime);

        [[nodiscard]] std::size_t width() const { return m_width; }

        [[nodiscard]] const std::vector<HarvestSpot> &spots() const { return m_spots; }

    private:
        std::size_t m_width{0};
        std::size_t m_height{0};
        std::vector<HarvestSpot> m_spots;
    };
}
