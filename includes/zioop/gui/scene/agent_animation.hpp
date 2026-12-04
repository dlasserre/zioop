#pragma once

#include <raylib.h>

#include "zioop/gui/assets/asset_library.hpp"

import std;


namespace gui::scene {
    inline constexpr float LookDuration = 1.6f;

    struct AgentMotion {
        Vector3 from{};
        Vector3 current{};
        Vector3 target{};

        float elapsed{0.0f};
        float rotation{0.0f};

        int animation{-1};
        int frame{0};
        float animationTimer{0.0f};

        std::size_t actionCount{0};
        int actionAnimation{-1};

        std::size_t level{0};
        bool ritual{false};
        float ritualTime{0.0f};
        float burst{0.0f};

        std::size_t lookCount{0};
        std::size_t attackCount{0};
        float lookTime{-1.0f};
        Vector3 lookDirection{0.0f, 0.0f, -1.0f};
    };

    struct Corpse {
        Vector3 position{};
        float rotation{0.0f};
        int frame{0};
        float animationTimer{0.0f};
    };

    [[nodiscard]] Vector3 LookVector(int direction);

    [[nodiscard]] int ActionAnimation(const assets::ModelRender &mesh, const std::string &action);

    void Face(AgentMotion &motion, Vector3 from, Vector3 to);

    void PlayOnce(AgentMotion &motion, int animation);

    void AdvanceMotion(AgentMotion &motion, const assets::ModelRender &model, float deltaTime);

    void AdvanceCorpse(Corpse &corpse, const assets::ModelRender &model, float deltaTime);
}
