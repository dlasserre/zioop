#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    struct Furnace {
        int puffs;
        float puff;
        float halo;
        int embers;
        float reach;
        float blow;
        int sparks;
    };

    struct Golem {
        static constexpr float STRIKE_START = 0.27f;
        static constexpr float STRIKE_END = 0.54f;

        std::array<Vector3, 2> steam{};
        Vector3 heart{};
        Vector3 fist{};
        Vector3 mouth{};
        Vector3 forward{};
        Vector3 target{};
        float height{};
        float walk{};
        Furnace furnace{};
        float strength{1.0f};
        float time{-1.0f};
        float charge{};
        float strike{};
        int seed{};
    };
}
