#pragma once

#include "zioop/gui/world/grass.hpp"
#include "zioop/gui/world/terrain/ground.hpp"
#include "zioop/gui/world/terrain/scenery.hpp"

import std;

namespace gui::world {
    void sowLawn(const Ground &ground, const Scenery &scenery, Grass &grass);
}
