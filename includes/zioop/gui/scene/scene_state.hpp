#pragma once

#include "zioop/gui/scene/snapshot.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/scene_events.hpp"
#include "zioop/gui/scene/harvest.hpp"
#include "zioop/gui/scene/mystery_boxes.hpp"

import std;

namespace gui::scene {
    class SceneState {
    public:
        void apply(const MatrixSnapshot &previous, const MatrixSnapshot &next, const assets::AssetLibrary &assets);

        void update(float deltaTime, const std::optional<Obstacle> &obstacle);

        void clearCorpses();

        [[nodiscard]] const std::vector<GiftFlight> &gifts() const { return m_events.gifts(); }

        [[nodiscard]] const std::vector<Blow> &blows() const { return m_events.blows(); }

        [[nodiscard]] const std::vector<Care> &cares() const { return m_events.cares(); }

        [[nodiscard]] const std::vector<Call> &calls() const { return m_events.calls(); }

        [[nodiscard]] const Motions &motions() const {
            return m_motions;
        }

        [[nodiscard]] const std::vector<Corpse> &corpses() const {
            return m_corpses;
        }

        [[nodiscard]] const Harvest &harvest() const { return m_harvest; }

        [[nodiscard]] const std::vector<MysteryBox> &boxes() const { return m_boxes.all(); }

    private:
        struct Changes {
            bool sameBoard;
            std::set<std::pair<std::size_t, std::size_t>> attackCells;
            Attacks attacks;
            std::vector<std::size_t> callers;
            std::vector<std::size_t> born;
        };

        void followAgent(std::size_t id, const AgentView &agent, const MatrixSnapshot &previous,
                         const assets::AssetLibrary &assets, Changes &changes);

        void noticeAction(std::size_t id, const AgentView &agent, AgentMotion &motion, const MatrixSnapshot &previous,
                          Changes &changes);

        void noticeGift(std::size_t id, const AgentView &agent, const MatrixSnapshot &previous, const MatrixSnapshot &next);

        void faceTargets(const Attacks &attacks);

        void removeMissing(const MatrixSnapshot &previous, const MatrixSnapshot &next, const Changes &changes);

        Motions m_motions;
        std::vector<Corpse> m_corpses;
        SceneEvents m_events;
        Harvest m_harvest;
        MysteryBoxes m_boxes;
    };
}
