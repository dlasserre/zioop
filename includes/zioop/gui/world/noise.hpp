#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    [[nodiscard]] float hash01(int x, int z, unsigned seed);

    [[nodiscard]] float smooth(float t);

    [[nodiscard]] float smoothClamped(float t);

    [[nodiscard]] float valueNoise(float x, float z, unsigned seed = 1337);

    [[nodiscard]] float valueNoise(Vector3 p, unsigned seed);

    [[nodiscard]] float cloudy(Vector3 p, int octaves, unsigned seed);

    [[nodiscard]] float ridged(Vector3 p, int octaves, unsigned seed);

    [[nodiscard]] float fbm(float x, float z);

    [[nodiscard]] float clump(int x, int z, float frequency, float offset);
}
