#pragma once

#include <raylib.h>

#include "zioop/gui/world/pond/pond_basin.hpp"
#include "zioop/gui/world/pond/pond_item.hpp"

import std;

namespace gui::world {
    struct PondFish {
        PlacedPondItem body;
        Vector3 stroke;
    };

    [[nodiscard]] std::array<PondFish, 6> fishAt(const PondBasin &basin, float time);
}
