#pragma once

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/agent_animation.hpp"
#include "zioop/gui/scene/harvest.hpp"
#include "zioop/gui/scene/mystery_boxes.hpp"

import std;


namespace gui::scene {
    // What this monster fights with.
    [[nodiscard]] Weapon WeaponOf(const AgentMotion &motion);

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

        [[nodiscard]] const std::vector<Blow> &blows() const { return m_blows; }

        [[nodiscard]] const std::vector<Care> &cares() const { return m_cares; }

        [[nodiscard]] const std::vector<Call> &calls() const { return m_calls; }

        [[nodiscard]] const std::unordered_map<std::size_t, AgentMotion> &motions() const {
            return m_motions;
        }

        [[nodiscard]] const std::vector<Corpse> &corpses() const {
            return m_corpses;
        }

        [[nodiscard]] const Harvest &harvest() const { return m_harvest; }

        [[nodiscard]] const std::vector<MysteryBox> &boxes() const { return m_boxes.all(); }

    private:
        // Attacker and target of each attack of this turn.
        using Attacks = std::vector<std::pair<std::size_t, std::size_t>>;

        void addBlows(const Attacks &attacks, const MatrixSnapshot &previous, const MatrixSnapshot &next);

        // Each caller gets one of the monsters of its team that were just born.
        void addCalls(const std::vector<std::size_t> &callers, std::vector<std::size_t> born, const MatrixSnapshot &next);

        std::unordered_map<std::size_t, AgentMotion> m_motions;
        std::vector<Corpse> m_corpses;
        std::vector<GiftFlight> m_gifts;
        std::vector<Blow> m_blows;
        std::vector<Care> m_cares;
        std::vector<Call> m_calls;
        Harvest m_harvest;
        MysteryBoxes m_boxes;
    };
}
