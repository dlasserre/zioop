#pragma once

#include <raylib.h>

#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/combat.hpp"

import std;


namespace gui::scene {
    inline constexpr float LookDuration = 1.6f;
    inline constexpr float BirthDuration = 1.7f;
    inline constexpr float DeathDuration = 2.1f;  // A monster killed in a fight vanishes at once, while standing.
    inline constexpr float LeaveDuration = 2.2f;  // The same without a fight, but slower.
    inline constexpr float BurstDuration = 1.5f;  // The light of a level up.
    inline constexpr float MarkDuration = 12.0f;  // The burnt ground stays a little longer.

    struct AgentMotion {
        const assets::ModelRender *body{}; // Monster of this agent, kept by the AssetLibrary.
        Vector3 from{};
        Vector3 current{};
        Vector3 target{};

        float elapsed{0.0f};
        float rotation{0.0f}; // Where it wants to look.
        float facing{0.0f};   // Where it looks now: it turns quickly, but not at once.

        int animation{-1};
        int frame{0};
        float animationTimer{0.0f};
        int previousAnimation{-1}; // The movement that ends while the new one starts.
        int previousFrame{0};
        float previousShare{0.0f};

        std::size_t actionCount{0};
        int actionAnimation{-1};

        std::size_t level{0};
        float age{0.0f}; // Since it was born: it needs an instant to appear.
        bool ritual{false};
        float ritualTime{0.0f};
        bool thinking{false};
        bool speaking{false};
        float thinkingTime{0.0f};
        float thoughtTime{0.0f}; // Since its thought is shown.
        float thought{0.0f};     // From 0 to 1: it thinks, long enough to be read.
        float quiet{1.0f};       // From 0 to 1: nothing else has the place of the bubble.
        float burst{0.0f};
        const assets::ModelRender *evolution{}; // Body that it gets at the top of the level up jump.
        float evolutionLight{0.0f};             // From 0 to 1: it shines while it changes.
        float growth{1.0f};                     // Drawn size: the new body starts as tall as the old one.

        float hitDelay{-1.0f}; // Time before it feels the blow, below 0 when none is coming.
        Vector3 push{};         // The last blow throws it back a little.
        float pushTime{1.0f};
        std::vector<Wound> wounds{};

        std::size_t lookCount{0};
        std::size_t attackCount{0};
        std::optional<Vector3> aim{}; // Where the target of its last attack stands.
        float lookTime{-1.0f};
        Vector3 lookDirection{0.0f, 0.0f, -1.0f};
    };

    // A monster that is gone from the board: it vanishes, then its mark on the ground fades.
    struct Corpse {
        std::size_t id{};
        std::size_t teamId{};
        AgentMotion motion{}; // Its last movement, stopped by the blow.
        bool peaceful{false}; // It left without a fight.
        float age{0.0f};      // Since the blow, below 0 while the blow is still coming.
    };

    // Something the monsters cannot walk through: they go around it on their way from one cell to the next.
    struct Obstacle {
        Vector2 center{};
        float radius{0.0f}; // Closest the middle of a monster can get.
    };

    [[nodiscard]] Vector3 LookVector(int direction);

    [[nodiscard]] int ActionAnimation(const assets::ModelRender &mesh, const std::string &action);

    void Face(AgentMotion &motion, Vector3 from, Vector3 to);

    void PlayOnce(AgentMotion &motion, int animation);

    // The blow lands: it throws the monster back and marks its skin.
    void TakeBlow(AgentMotion &motion, const Blow &blow);

    // Its life is full again: the marks close.
    void CloseWounds(AgentMotion &motion);

    void AdvanceMotion(AgentMotion &motion, float deltaTime);

    void WalkAround(AgentMotion &motion, const Obstacle &obstacle);

    void AdvanceCorpse(Corpse &corpse, float deltaTime);

    // Nothing is left to draw, not even the mark on the ground.
    [[nodiscard]] bool IsGone(const Corpse &corpse);

    // How much of the body is there, from 0 to 1.
    [[nodiscard]] float Presence(const AgentMotion &motion);

    [[nodiscard]] float Presence(const Corpse &corpse);
}
