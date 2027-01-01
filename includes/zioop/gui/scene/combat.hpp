#pragma once

#include <raylib.h>

import std;


namespace gui::scene {
    enum class Weapon { Claws, Fire, Lightning, Iron, Glow };

    struct Wound {
        static constexpr std::size_t Most = 6;
        static constexpr float CloseDuration = 1.5f;

        Weapon weapon{};
        std::size_t level{1};
        int seed{};
        float age{0.0f};
        float closing{-1.0f};
    };

    struct Blow {
        static constexpr float Duration = 1.6f;

        std::size_t victimId{};
        Weapon weapon{};
        std::size_t level{1};
        Vector3 place{};
        Vector3 direction{};
        float height{};
        int damage{};
        float lifeBefore{};
        float lifeAfter{};
        int seed{};
        float delay{};
        float age{0.0f};
    };

    struct Care {
        static constexpr float Duration = 2.0f;

        std::size_t id{};
        int gain{};
        float lifeBefore{};
        float lifeAfter{};
        float age{0.0f};
    };

    struct Call {
        static constexpr float Duration = 2.2f;
        static constexpr float Leave = 0.40f;
        static constexpr float Land = 1.05f;

        std::size_t callerId{};
        std::size_t bornId{};
        std::size_t teamId{};
        float age{0.0f};
    };
}
