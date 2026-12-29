#pragma once

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/agent_animation.hpp"
#include "zioop/gui/scene/harvest.hpp"

import std;


namespace gui::scene {
    struct GiftFlight {
        static constexpr float Duration = 0.75f;
        Vector3 from;
        std::size_t targetId;
        int resource;
        float age{};
    };

    class SceneState {
    public:
        void apply(const MatrixSnapshot &previous, const MatrixSnapshot &next, const assets::AssetLibrary &assets);

        void update(float deltaTime, const std::optional<Obstacle> &obstacle);

        void clearCorpses();

        [[nodiscard]] const std::vector<GiftFlight> &gifts() const { return m_gifts; }

        [[nodiscard]] const std::unordered_map<std::size_t, AgentMotion> &motions() const {
            return m_motions;
        }

        [[nodiscard]] const std::vector<Corpse> &corpses() const {
            return m_corpses;
        }

        [[nodiscard]] const Harvest &harvest() const { return m_harvest; }

    private:
        std::unordered_map<std::size_t, AgentMotion> m_motions;
        std::vector<Corpse> m_corpses;
        std::vector<GiftFlight> m_gifts;
        Harvest m_harvest;
    };
}
