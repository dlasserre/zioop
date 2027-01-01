#pragma once

#include <raylib.h>

#include "zioop/gui/assets/asset_library.hpp"

import std;

namespace gui::render {
    struct Fierceness {
        float crest;
        float back;
        int embers;
        float halo;
        float reach;
        float breath;
        int puffs;
    };

    struct FirePoints {
        std::array<Vector3, assets::FireSockets::Crest> crest{};
        std::array<Vector3, assets::FireSockets::Back> back{};
        std::array<Vector3, 2> nose{};
        Vector3 mouth{};
        Vector3 center{};
        Vector3 forward{};
        Vector3 wind{};
        float height{};
    };

    struct Dragon {
        static constexpr float BREATH_START = 0.27f;
        static constexpr float BREATH_END = 0.54f;

        FirePoints points;
        Fierceness fierceness;
        float time;
        float charge;
        int seed;
    };
}
