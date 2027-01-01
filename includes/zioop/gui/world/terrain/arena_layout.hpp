#pragma once

#include "zioop/gui/world/fountain.hpp"
#include "zioop/gui/world/terrain/flames.hpp"
#include "zioop/gui/world/terrain/ground.hpp"
#include "zioop/gui/world/terrain/scenery.hpp"

import std;

namespace gui::world {
    void surroundWithFence(const Ground &ground, Scenery &scenery);

    void lightArena(const Ground &ground, Scenery &scenery, Flames &flames);

    void layArena(const Ground &ground, Scenery &scenery, Fountain &fountain);
}
