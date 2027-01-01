#pragma once

#include <raylib.h>

#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/combat.hpp"

import std;


namespace gui::scene {
    inline constexpr float LookDuration = 1.6f;
    inline constexpr float BirthDuration = 1.7f;
    inline constexpr float DeathDuration = 2.1f;
    inline constexpr float LeaveDuration = 2.2f;
    inline constexpr float BurstDuration = 1.5f;
    inline constexpr float MarkDuration = 12.0f;

    struct AgentMotion {
        const assets::ModelRender *body{};
        Vector3 from{};
        Vector3 current{};
        Vector3 target{};

        float elapsed{0.0f};
        float rotation{0.0f};
        float facing{0.0f};

        int animation{-1};
        int frame{0};
        float animationTimer{0.0f};
        int previousAnimation{-1};
        int previousFrame{0};
        float previousShare{0.0f};

        std::size_t actionCount{0};
        int actionAnimation{-1};

        std::size_t level{0};
        float age{0.0f};
        bool ritual{false};
        float ritualTime{0.0f};
        bool thinking{false};
        bool speaking{false};
        float thinkingTime{0.0f};
        float thoughtTime{0.0f};
        float thought{0.0f};
        float quiet{1.0f};
        float burst{0.0f};
        const assets::ModelRender *evolution{};
        float evolutionLight{0.0f};
        float growth{1.0f};

        float hitDelay{-1.0f};
        Vector3 push{};
        float pushTime{1.0f};
        std::vector<Wound> wounds{};

        std::size_t lookCount{0};
        std::size_t attackCount{0};
        std::optional<Vector3> aim{};
        float lookTime{-1.0f};
        Vector3 lookDirection{0.0f, 0.0f, -1.0f};
    };

    struct Corpse {
        std::size_t id{};
        std::size_t teamId{};
        AgentMotion motion{};
        bool peaceful{false};
        float age{0.0f};
    };

    struct Obstacle {
        Vector2 center{};
        float radius{0.0f};
    };

    [[nodiscard]] Vector3 lookVector(int direction);

    [[nodiscard]] int actionAnimation(const assets::ModelRender &mesh, const std::string &action);

    void face(AgentMotion &motion, Vector3 from, Vector3 to);

    void playOnce(AgentMotion &motion, int animation);

    void takeBlow(AgentMotion &motion, const Blow &blow);

    void closeWounds(AgentMotion &motion);

    void advanceMotion(AgentMotion &motion, float deltaTime);

    void walkAround(AgentMotion &motion, const Obstacle &obstacle);

    void advanceCorpse(Corpse &corpse, float deltaTime);

    [[nodiscard]] bool isGone(const Corpse &corpse);

    [[nodiscard]] float presence(const AgentMotion &motion);

    [[nodiscard]] float presence(const Corpse &corpse);
}
