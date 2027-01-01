#include "zioop/gui/world/noise.hpp"

#include <raymath.h>

import std;

namespace gui::world {
    float hash01(const int x, const int z, const unsigned seed) {
        unsigned h = static_cast<unsigned>(x) * 374761393u
                     + static_cast<unsigned>(z) * 668265263u
                     + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h ^= h >> 16;
        return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0x1000000u);
    }

    float smooth(const float t) { return t * t * (3.0f - 2.0f * t); }

    float smoothClamped(const float t) { return smooth(Clamp(t, 0.0f, 1.0f)); }

    float valueNoise(const float x, const float z, const unsigned seed) {
        const int x0 = static_cast<int>(std::floor(x));
        const int z0 = static_cast<int>(std::floor(z));
        const float tx = smooth(x - static_cast<float>(x0));
        const float tz = smooth(z - static_cast<float>(z0));

        const float a = hash01(x0, z0, seed);
        const float b = hash01(x0 + 1, z0, seed);
        const float c = hash01(x0, z0 + 1, seed);
        const float d = hash01(x0 + 1, z0 + 1, seed);

        return Lerp(Lerp(a, b, tx), Lerp(c, d, tx), tz);
    }

    float valueNoise(const Vector3 p, const unsigned seed) {
        const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
        const int x = static_cast<int>(fx), y = static_cast<int>(fy) * 7919, z = static_cast<int>(fz);
        const float tx = smooth(p.x - fx), ty = smooth(p.y - fy), tz = smooth(p.z - fz);
        const auto layer = [&](const int offset) {
            const int row = z + y + offset;
            return Lerp(Lerp(hash01(x, row, seed), hash01(x + 1, row, seed), tx),
                        Lerp(hash01(x, row + 1, seed), hash01(x + 1, row + 1, seed), tx), tz);
        };
        return Lerp(layer(0), layer(7919), ty) * 2.0f - 1.0f;
    }

    float cloudy(Vector3 p, const int octaves, const unsigned seed) {
        float sum = 0.0f, weight = 0.5f;
        for (int i = 0; i < octaves; ++i, weight *= 0.5f, p = Vector3Scale(p, 2.03f)) {
            sum += weight * valueNoise(p, seed + static_cast<unsigned>(i));
        }
        return sum;
    }

    float ridged(Vector3 p, const int octaves, const unsigned seed) {
        float sum = 0.0f, weight = 0.55f;
        for (int i = 0; i < octaves; ++i, weight *= 0.45f, p = Vector3Scale(p, 2.17f)) {
            sum += weight * std::abs(valueNoise(p, seed + static_cast<unsigned>(i)));
        }
        return sum;
    }

    float fbm(const float x, const float z) {
        float sum = 0.0f, amplitude = 0.5f, frequency = 1.0f;
        for (int i = 0; i < 3; ++i) {
            sum += amplitude * valueNoise(x * frequency, z * frequency);
            frequency *= 2.0f;
            amplitude *= 0.5f;
        }
        return sum / 0.875f;
    }

    float clump(const int x, const int z, const float frequency, const float offset) {
        return smooth(Clamp(
            (fbm(static_cast<float>(x) * frequency + offset,
                 static_cast<float>(z) * frequency + offset) - 0.5f) / 0.25f,
            0.0f, 1.0f));
    }
}
