#include "zioop/gui/scene/scene_events.hpp"

import std;

namespace gui::scene {
    namespace {
        Vector3 Along(const Vector3 from, const Vector3 to) {
            const float dx = to.x - from.x, dz = to.z - from.z;
            const float length = std::hypot(dx, dz);
            return length > 0.0f ? Vector3{dx / length, 0.0f, dz / length} : Vector3{0.0f, 0.0f, 1.0f};
        }

        float LifeShare(const int health, const AgentView &agent) {
            return std::clamp(static_cast<float>(health) / static_cast<float>(std::max(1, agent.maxHealth)), 0.0f, 1.0f);
        }
    }

    Weapon WeaponOf(const AgentMotion &motion) {
        return motion.body->fire.mouth >= 0    ? Weapon::Fire
               : motion.body->bolt.mouth >= 0  ? Weapon::Lightning
               : motion.body->forge.mouth >= 0 ? Weapon::Iron
               : motion.body->lamp.mouth >= 0  ? Weapon::Glow
                                               : Weapon::Claws;
    }

    float ArrivalOf(const Weapon weapon) {
        switch (weapon) {
            case Weapon::Fire: return 0.44f;
            case Weapon::Lightning: return 0.33f;
            case Weapon::Iron: return 0.40f;
            case Weapon::Glow: return 0.40f;
            case Weapon::Claws: break;
        }
        return 0.20f;
    }

    void SceneEvents::clear() {
        m_gifts.clear();
        m_blows.clear();
        m_cares.clear();
        m_calls.clear();
    }

    void SceneEvents::addGift(const GiftFlight &gift) {
        m_gifts.push_back(gift);
    }

    void SceneEvents::addCare(const std::size_t id, const int healthBefore, const AgentView &agent) {
        m_cares.push_back({
            .id = id,
            .gain = std::max(0, agent.health - healthBefore),
            .lifeBefore = LifeShare(healthBefore, agent),
            .lifeAfter = LifeShare(agent.health, agent)
        });
    }

    void SceneEvents::addBlows(const Motions &motions, const Attacks &attacks, const MatrixSnapshot &previous, const MatrixSnapshot &next) {
        for (const auto &[attackerId, targetId]: attacks) {
            const auto victim = motions.find(targetId);
            const auto before = previous.agents.find(targetId);
            if (victim == motions.end() || before == previous.agents.end()) {
                continue;
            }
            const AgentMotion &attacker = motions.at(attackerId);
            int levels = 0, stronger = 0;
            for (const auto &[otherId, otherTarget]: attacks) {
                if (otherTarget == targetId) {
                    const int level = std::max(1, static_cast<int>(motions.at(otherId).level));
                    levels += level;
                    stronger += otherId < attackerId ? level : 0;
                }
            }
            const int level = std::max(1, static_cast<int>(attacker.level));
            const auto now = next.agents.find(targetId);
            const int left = now != next.agents.end() ? now->second.health : 0;
            const int loss = std::max(0, before->second.health - left);
            const int first = loss * stronger / levels, last = loss * (stronger + level) / levels;
            m_blows.push_back({
                .victimId = targetId,
                .weapon = WeaponOf(attacker),
                .level = attacker.level,
                .place = victim->second.target,
                .direction = Along(attacker.target, victim->second.target),
                .height = victim->second.body->height * victim->second.growth,
                .damage = last - first,
                .lifeBefore = LifeShare(before->second.health - first, before->second),
                .lifeAfter = LifeShare(before->second.health - last, before->second),
                .seed = static_cast<int>(attackerId * 7919 + attacker.attackCount * 104729),
                .delay = victim->second.hitDelay,
                .age = -victim->second.hitDelay
            });
        }
    }

    void SceneEvents::addCalls(Motions &motions, const std::vector<std::size_t> &callers, std::vector<std::size_t> born, const MatrixSnapshot &next) {
        for (const std::size_t callerId: callers) {
            const std::size_t team = next.agents.at(callerId).teamId;
            const auto found = std::ranges::find_if(born, [&](const std::size_t id) { return next.agents.at(id).teamId == team; });
            if (found == born.end()) {
                continue;
            }
            m_calls.push_back({.callerId = callerId, .bornId = *found, .teamId = team});
            motions.at(*found).age = -Call::Land;
            born.erase(found);
        }
    }

    void SceneEvents::update(const float deltaTime, Motions &motions) {
        std::erase_if(m_gifts, [&](GiftFlight &gift) {
            gift.age += deltaTime;
            return gift.age >= GiftFlight::Duration || !motions.contains(gift.targetId);
        });

        for (Blow &blow: m_blows) {
            const bool coming = blow.age < 0.0f;
            blow.age += deltaTime;
            const auto victim = motions.find(blow.victimId);
            if (coming && blow.age >= 0.0f && victim != motions.end()) {
                TakeBlow(victim->second, blow);
            }
        }
        std::erase_if(m_blows, [](const Blow &blow) { return blow.age >= Blow::Duration; });
        std::erase_if(m_cares, [&](Care &care) {
            care.age += deltaTime;
            return care.age >= Care::Duration || !motions.contains(care.id);
        });
        std::erase_if(m_calls, [&](Call &call) {
            call.age += deltaTime;
            return call.age >= Call::Duration || !motions.contains(call.callerId) || !motions.contains(call.bornId);
        });
    }
}
