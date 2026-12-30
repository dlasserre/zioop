#pragma once

#include <raylib.h>

import std;


namespace gui::scene {
    enum class Weapon { Claws, Fire, Lightning, Iron, Glow };

    // A mark on the skin. It stays there until the monster gets its life back.
    struct Wound {
        static constexpr std::size_t Most = 6;
        static constexpr float CloseDuration = 1.5f;

        Weapon weapon{};
        std::size_t level{1}; // Of the attacker: a big one leaves big marks.
        int seed{};           // Chooses the place and the shape of the mark.
        float age{0.0f};
        float closing{-1.0f}; // Since it started to heal, below 0 before.
    };

    // One blow, from the attacker to its victim.
    struct Blow {
        static constexpr float Duration = 1.6f;

        std::size_t victimId{};
        Weapon weapon{};
        std::size_t level{1};
        Vector3 place{};     // Where the victim stands.
        Vector3 direction{}; // From the attacker to the victim, on the ground.
        float height{};      // Of the victim.
        int damage{};
        float lifeBefore{}; // Shares of the full life, from 0 to 1.
        float lifeAfter{};
        int seed{};
        float delay{};   // From the start of the attack to the blow.
        float age{0.0f}; // Below 0 while it is coming.
    };

    // A monster drinks magic water.
    struct Care {
        static constexpr float Duration = 2.0f;

        std::size_t id{};
        int gain{};
        float lifeBefore{};
        float lifeAfter{};
        float age{0.0f};
    };

    // A monster calls a new one: a light flies from the first to the second.
    struct Call {
        static constexpr float Duration = 2.2f;
        static constexpr float Leave = 0.40f; // The light leaves the circle,
        static constexpr float Land = 1.05f;  // then the new monster starts to appear.

        std::size_t callerId{};
        std::size_t bornId{};
        std::size_t teamId{};
        float age{0.0f};
    };
}
