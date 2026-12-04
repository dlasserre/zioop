#pragma once

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/agent_animation.hpp"

import std;


namespace gui::scene {
    class SceneState {
    public:
        void apply(const MatrixSnapshot &previous, const MatrixSnapshot &next, const assets::ModelRender &model);

        void update(const assets::ModelRender &model, float deltaTime);

        void clearCorpses();

        [[nodiscard]] const std::unordered_map<std::size_t, AgentMotion> &motions() const {
            return m_motions;
        }

        [[nodiscard]] const std::vector<Corpse> &corpses() const {
            return m_corpses;
        }

    private:
        std::unordered_map<std::size_t, AgentMotion> m_motions;
        std::vector<Corpse> m_corpses;
    };
}
