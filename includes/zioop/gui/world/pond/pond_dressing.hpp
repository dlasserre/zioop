#pragma once

#include <raylib.h>

#include "zioop/gui/world/pond/pond_basin.hpp"
#include "zioop/gui/world/pond/pond_item.hpp"

import std;

namespace gui::world {
    struct PondSpot {
        Vector3 position;
        float height;
        float angle;
        bool bush{false};
    };

    struct PondDressing {
        std::vector<PlacedPondItem> still;
        std::vector<PlacedPondItem> floating;
        std::vector<PondSpot> surroundings;
    };

    [[nodiscard]] PondDressing dressPond(const PondBasin &basin, const PondBasin::Heights &ground);
}
