#pragma once

#include <raylib.h>

#include "zioop/gui/world/pond/pond_basin.hpp"

import std;

namespace gui::world {
    struct PondMeshes {
        std::array<Mesh, 2> bed{};
        std::array<Mesh, 2> surface{};
        BoundingBox brook{};
    };

    [[nodiscard]] PondMeshes buildPondMeshes(
        const PondBasin &basin,
        const PondBasin::Heights &ground,
        const std::vector<Vector3> &stream,
        const PondBasin::Heights &brook
    );

    void unloadPondMeshes(const PondMeshes &meshes);
}
