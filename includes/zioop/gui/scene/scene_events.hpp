#pragma once

#include "zioop/gui/scene/agent_animation.hpp"
#include "zioop/gui/scene/snapshot.hpp"

import std;

namespace gui::scene {
    using Motions = std::unordered_map<std::size_t, AgentMotion>;

    using Attacks = std::vector<std::pair<std::size_t, std::size_t>>;

    [[nodiscard]] Weapon weaponOf(const AgentMotion &motion);

    [[nodiscard]] float arrivalOf(Weapon weapon);

    struct GiftFlight {
        static constexpr float Duration = 0.75f;
        Vector3 from;
        std::size_t targetId;
        int resource;
        float age{};
    };

    class SceneEvents {
    public:
        void clear();

        void addGift(const GiftFlight &gift);

        void addCare(std::size_t id, int healthBefore, const AgentView &agent);

        void addBlows(const Motions &motions, const Attacks &attacks, const MatrixSnapshot &previous, const MatrixSnapshot &next);

        void addCalls(Motions &motions, const std::vector<std::size_t> &callers, std::vector<std::size_t> born, const MatrixSnapshot &next);

        void update(float deltaTime, Motions &motions);

        [[nodiscard]] const std::vector<GiftFlight> &gifts() const { return m_gifts; }

        [[nodiscard]] const std::vector<Blow> &blows() const { return m_blows; }

        [[nodiscard]] const std::vector<Care> &cares() const { return m_cares; }

        [[nodiscard]] const std::vector<Call> &calls() const { return m_calls; }

    private:
        std::vector<GiftFlight> m_gifts;
        std::vector<Blow> m_blows;
        std::vector<Care> m_cares;
        std::vector<Call> m_calls;
    };
}
