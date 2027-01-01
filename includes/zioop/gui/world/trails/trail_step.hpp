#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    enum class TrailTrace { Fire, Earth, Storm, Light };

    struct TrailStep {
        static constexpr int MAX_LEVEL = 5;
        static constexpr float DURATION = 4.0f;

        TrailTrace trace;
        Vector3 place;
        Vector3 last;
        float size;
        int level;
        int seed;
        std::size_t owner;
        bool rest{false};
        float age{0.0f};

        [[nodiscard]] float grow(const float small, const float big) const {
            return std::lerp(small, big, static_cast<float>(level - 1) / static_cast<float>(MAX_LEVEL - 1));
        }
    };
}
