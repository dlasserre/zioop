#pragma once

#include "zioop/gui/world/terrain/ground.hpp"
#include "zioop/gui/world/terrain/scenery.hpp"

import std;

namespace gui::world {
    void surroundPond(const Ground &ground, Scenery &scenery);

    void scatterSolids(const Ground &ground, Scenery &scenery);

    void scatterPlants(const Ground &ground, Scenery &scenery);
}
