#pragma once

#include <raylib.h>

#include "zioop/gui/world/terrain/ground.hpp"

import std;

namespace gui::world {
    [[nodiscard]] Mesh buildGroundChunk(const Ground &ground, int cx0, int cz0, int cellsX, int cellsZ);

    [[nodiscard]] Mesh buildIsletMesh(const Islet &islet);
}
