#pragma once

#include <raylib.h>

#include "zioop/gui/world/grass.hpp"
#include "zioop/gui/world/terrain/ground.hpp"
#include "zioop/gui/world/terrain/scenery.hpp"

import std;

namespace gui::world {
    [[nodiscard]] std::vector<Mesh> dressIslets(const Ground &ground, Scenery &scenery, Grass &grass);

    void floatRocks(const Ground &ground, Scenery &scenery);
}
