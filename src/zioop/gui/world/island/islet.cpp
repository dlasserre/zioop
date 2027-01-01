#include "zioop/gui/world/island/islet.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    float Islet::edgeAt(const float angle) const {
        return radius * (1.0f + 0.35f * cloudy({std::cos(angle) * 1.6f + 5.0f, 0.5f, std::sin(angle) * 1.6f + 5.0f}, 3, 400 + seed * 10));
    }

    float Islet::topAt(const float x, const float z) const {
        const float far = std::hypot(x, z) / edgeAt(std::atan2(z, x));
        return position.y + 0.16f * radius * (1.0f - far * far)
               + 0.20f * cloudy({x * 0.7f, 0.5f, z * 0.7f}, 2, 500 + seed) - 0.18f * smoothClamped((far - 0.82f) / 0.18f);
    }

    std::vector<Islet> scatterIslets(const Vector2 middle, const Vector2 half) {
        const Vector2 side{half.x + 9.5f, half.y + 9.5f};
        return {
            {{middle.x - side.x * 1.42f, 1.8f, middle.y - side.y * 0.62f}, 2.5f, 1u},
            {{middle.x - side.x * 0.62f, -1.2f, middle.y - side.y * 1.52f}, 2.0f, 2u},
            {{middle.x + side.x * 0.55f, 2.6f, middle.y - side.y * 1.60f}, 2.9f, 3u},
            {{middle.x + side.x * 1.55f, -0.6f, middle.y - side.y * 0.45f}, 2.2f, 4u},
            {{middle.x - side.x * 1.55f, -2.2f, middle.y + side.y * 0.70f}, 1.9f, 5u},
            {{middle.x - side.x * 0.40f, 1.2f, middle.y + side.y * 1.62f}, 2.4f, 6u},
            {{middle.x + side.x * 1.35f, -3.0f, middle.y + side.y * 0.95f}, 1.5f, 7u},
            {{middle.x - side.x * 2.05f, 4.2f, middle.y - side.y * 1.35f}, 3.2f, 8u}
        };
    }
}
