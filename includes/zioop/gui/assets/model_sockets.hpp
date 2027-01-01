#pragma once

#include <raylib.h>

import std;

namespace gui::assets {
    struct FireSockets {
        static constexpr std::size_t Crest = 11;
        static constexpr std::size_t Back = 4;

        std::array<int, Crest> crest{};
        std::array<int, Back> back{};
        std::array<int, 2> nose{};
        int mouth{-1};
    };

    struct BoltSockets {
        static constexpr std::size_t Back = 4;

        std::array<int, Back> back{};
        std::array<int, 2> antenna{};
        int tail{-1};
        int mouth{-1};
    };

    struct ForgeSockets {
        std::array<int, 2> steam{};
        int heart{-1};
        int fist{-1};
        int mouth{-1};
    };

    struct LampSockets {
        std::vector<int> hands{};
        std::vector<int> drops{};
        int flame{-1};
        int tip{-1};
        int mouth{-1};
    };

    [[nodiscard]] int findBone(const Model &model, std::string_view name);

    [[nodiscard]] FireSockets findFireSockets(const Model &model);

    [[nodiscard]] BoltSockets findBoltSockets(const Model &model);

    [[nodiscard]] ForgeSockets findForgeSockets(const Model &model);

    [[nodiscard]] LampSockets findLampSockets(const Model &model);
}
