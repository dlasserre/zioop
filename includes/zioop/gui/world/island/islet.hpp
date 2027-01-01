#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    struct Islet {
        Vector3 position;
        float radius;
        unsigned seed;

        [[nodiscard]] float topAt(float x, float z) const;

        [[nodiscard]] float edgeAt(float angle) const;
    };

    [[nodiscard]] std::vector<Islet> scatterIslets(Vector2 middle, Vector2 half);
}
