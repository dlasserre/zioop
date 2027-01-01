#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    struct HangingRock {
        Vector3 middle;
        float depth;
        int columns;
        int rows;
        unsigned seed;
    };

    [[nodiscard]] std::vector<Mesh> buildRockMeshes(
        const HangingRock &rock,
        const std::function<float(float)> &outline,
        const std::function<float(float, float)> &top,
        Vector3 lip
    );
}
