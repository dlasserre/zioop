#pragma once

#include <raylib.h>

#include "zioop/gui/world/pond/pond_basin.hpp"

import std;

namespace gui::world {
    void drawPondMist(const PondBasin &basin, const Camera3D &camera, Texture2D puff, float time, float night);
}
