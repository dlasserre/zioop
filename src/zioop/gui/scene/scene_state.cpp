#include "zioop/gui/scene/scene_state.hpp"

import std;


namespace gui::scene {
    // How long each blow needs to reach its target, in seconds.
    static float ArrivalOf(const Weapon weapon) {
        switch (weapon) {
            case Weapon::Fire: return 0.44f;
            case Weapon::Lightning: return 0.33f;
            case Weapon::Iron: return 0.40f;
            case Weapon::Glow: return 0.40f;
            case Weapon::Claws: break;
        }
        return 0.20f;
    }

    Weapon WeaponOf(const AgentMotion &motion) {
        return motion.body->fire.mouth >= 0    ? Weapon::Fire
               : motion.body->bolt.mouth >= 0  ? Weapon::Lightning
               : motion.body->forge.mouth >= 0 ? Weapon::Iron
               : motion.body->lamp.mouth >= 0  ? Weapon::Glow
                                               : Weapon::Claws;
    }

    // The way from one place to another, on the ground.
    static Vector3 Along(const Vector3 from, const Vector3 to) {
        const float dx = to.x - from.x, dz = to.z - from.z;
        const float length = std::hypot(dx, dz);
        return length > 0.0f ? Vector3{dx / length, 0.0f, dz / length} : Vector3{0.0f, 0.0f, 1.0f};
    }

    static float LifeShare(const int health, const AgentView &agent) {
        return std::clamp(static_cast<float>(health) / static_cast<float>(std::max(1, agent.maxHealth)), 0.0f, 1.0f);
    }

    void SceneState::addBlows(const Attacks &attacks, const MatrixSnapshot &previous, const MatrixSnapshot &next) {
        for (const auto &[attackerId, targetId]: attacks) {
            const auto victim = m_motions.find(targetId);
            const auto before = previous.agents.find(targetId);
            if (victim == m_motions.end() || before == previous.agents.end()) {
                continue;
            }
            const AgentMotion &attacker = m_motions.at(attackerId);
            // Several monsters can hit the same one: each blow gets its part of the lost life.
            int levels = 0, stronger = 0;
            for (const auto &[otherId, otherTarget]: attacks) {
                if (otherTarget == targetId) {
                    const int level = std::max(1, static_cast<int>(m_motions.at(otherId).level));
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

    void SceneState::addCalls(const std::vector<std::size_t> &callers, std::vector<std::size_t> born, const MatrixSnapshot &next) {
        for (const std::size_t callerId: callers) {
            const std::size_t team = next.agents.at(callerId).teamId;
            const auto found = std::ranges::find_if(born, [&](const std::size_t id) { return next.agents.at(id).teamId == team; });
            if (found == born.end()) {
                continue;
            }
            m_calls.push_back({.callerId = callerId, .bornId = *found, .teamId = team});
            m_motions.at(*found).age = -Call::Land; // It waits for the light.
            born.erase(found);
        }
    }

    void SceneState::apply(const MatrixSnapshot &previous, const MatrixSnapshot &next,
                           const assets::AssetLibrary &assets) {
        std::set<std::pair<std::size_t, std::size_t> > attackCells;
        Attacks attacks;
        std::vector<std::size_t> callers, born;

        const bool sameBoard = previous.width == next.width && previous.height == next.height;
        if (!sameBoard) {
            m_gifts.clear();
            m_blows.clear();
            m_cares.clear();
            m_calls.clear();
        }
        m_harvest.apply(previous, next);
        m_boxes.apply(previous, next);
        for (const auto &[id, agent]: next.agents) {
            auto [it, inserted] = m_motions.try_emplace(id);
            auto &motion = it->second;
            const assets::ModelRender &look = assets.agent(agent.model, agent.level);
            const bool levelUp = !inserted && motion.level > 0 && agent.level > motion.level;
            if (levelUp && &look != motion.body) {
                motion.evolution = &look;
            } else if (motion.evolution != &look) {
                motion.body = &look;
                motion.evolution = nullptr;
            }
            const assets::ModelRender &model = *motion.body;

            if (inserted) {
                motion.from = agent.position;
                motion.target = agent.position;
                motion.current = agent.position;
                motion.actionCount = agent.actionCount;
                motion.attackCount = agent.attackCount;
                // The monsters of a board that was just opened are already there.
                motion.age = sameBoard ? 0.0f : BirthDuration;
                if (sameBoard) {
                    born.push_back(id);
                }
            } else {
                const auto &target = agent.position;
                const bool move =
                        target.x != motion.target.x ||
                        target.y != motion.target.y ||
                        target.z != motion.target.z;
                if (move) {
                    const float dx = target.x - motion.current.x;
                    const float dz = target.z - motion.current.z;
                    if (dx != 0.0f || dz != 0.0f) {
                        motion.rotation = std::atan2(dx, dz) * RAD2DEG;
                    }

                    motion.from = motion.current;
                    motion.target = target;
                    motion.elapsed = 0.0f;
                }

                if (agent.actionCount != motion.actionCount) {
                    motion.actionCount = agent.actionCount;
                    if (agent.action == "ATTACK") {
                        attackCells.insert({agent.x, agent.y});
                    } else if (agent.action == "INVOCATION") {
                        callers.push_back(id);
                    } else if (agent.action == "HEAL") {
                        const auto before = previous.agents.find(id);
                        const int health = before != previous.agents.end() ? before->second.health : agent.health;
                        m_cares.push_back({
                            .id = id,
                            .gain = std::max(0, agent.health - health),
                            .lifeBefore = LifeShare(health, agent),
                            .lifeAfter = LifeShare(agent.health, agent)
                        });
                    }
                    PlayOnce(motion, ActionAnimation(model, agent.action));
                }

                if (agent.attackTarget && agent.attackCount != motion.attackCount) {
                    motion.attackCount = agent.attackCount;
                    attackCells.insert({agent.x, agent.y});
                    attacks.emplace_back(id, *agent.attackTarget);
                }

                if (levelUp) {
                    PlayOnce(motion, model.levelUpAnimation);
                    motion.burst = BurstDuration;
                }
            }
            if (sameBoard && agent.give && next.agents.contains(agent.give->targetId)) {
                const auto before = previous.agents.find(id);
                if (before != previous.agents.end()) {
                    const auto &last = before->second.give;
                    if (agent.give->count > (last ? last->count : 0)) {
                        m_gifts.push_back({motion.current, agent.give->targetId, agent.give->resource});
                    }
                }
            }
            if (agent.health >= agent.maxHealth) {
                CloseWounds(motion);
            }
            motion.level = agent.level;
            motion.ritual = agent.ritual;
            motion.thinking = agent.thinking;
            motion.speaking = !agent.message.empty();

            if (inserted) {
                motion.lookCount = agent.lookCount;
            } else if (agent.lookDirection && agent.lookCount != motion.lookCount) {
                motion.lookCount = agent.lookCount;
                motion.lookDirection = LookVector(*agent.lookDirection);
                motion.lookTime = 0.0f;
                motion.rotation = std::atan2(motion.lookDirection.x, motion.lookDirection.z) * RAD2DEG;
            }
        }

        for (const auto &[attackerId, targetId]: attacks) {
            auto &attacker = m_motions.at(attackerId);
            const auto victim = m_motions.find(targetId);
            if (victim == m_motions.end()) {
                attacker.aim.reset();
                PlayOnce(attacker, attacker.body->attackAnimation);
                continue;
            }
            Face(attacker, attacker.target, victim->second.target);
            Face(victim->second, victim->second.target, attacker.target);
            PlayOnce(attacker, attacker.body->attackAnimation);
            attacker.aim = victim->second.target;
            victim->second.hitDelay = ArrivalOf(WeaponOf(attacker));
        }
        addBlows(attacks, previous, next);
        if (sameBoard) {
            addCalls(callers, std::move(born), next);
        }

        constexpr std::size_t MaxCorpses = 64;
        for (auto it = m_motions.begin(); it != m_motions.end();) {
            if (next.agents.contains(it->first)) {
                ++it;
                continue;
            }
            const auto known = previous.agents.find(it->first);
            if (known != previous.agents.end() && sameBoard) {
                AgentMotion &motion = it->second;
                const bool killed = attackCells.contains({known->second.x, known->second.y}) ||
                                    std::ranges::contains(attacks | std::views::values, it->first);
                const float delay = killed ? std::max(motion.hitDelay, 0.0f) : 0.0f;
                motion.hitDelay = -1.0f;
                m_corpses.push_back({
                    .id = it->first,
                    .teamId = known->second.teamId,
                    .motion = motion,
                    .peaceful = !killed,
                    .age = -delay
                });
                if (m_corpses.size() > MaxCorpses) {
                    m_corpses.erase(m_corpses.begin());
                }
            }
            it = m_motions.erase(it);
        }
    }

    void SceneState::update(const float deltaTime, const std::optional<Obstacle> &obstacle) {
        m_harvest.update(deltaTime);
        m_boxes.update(deltaTime);
        for (auto &motion: m_motions | std::views::values) {
            AdvanceMotion(motion, deltaTime);
            if (obstacle) {
                WalkAround(motion, *obstacle);
            }
        }

        std::erase_if(m_gifts, [&](GiftFlight &gift) {
            gift.age += deltaTime;
            return gift.age >= GiftFlight::Duration || !m_motions.contains(gift.targetId);
        });

        for (Blow &blow: m_blows) {
            const bool coming = blow.age < 0.0f;
            blow.age += deltaTime;
            const auto victim = m_motions.find(blow.victimId);
            if (coming && blow.age >= 0.0f && victim != m_motions.end()) {
                TakeBlow(victim->second, blow);
            }
        }
        std::erase_if(m_blows, [](const Blow &blow) { return blow.age >= Blow::Duration; });
        std::erase_if(m_cares, [&](Care &care) {
            care.age += deltaTime;
            return care.age >= Care::Duration || !m_motions.contains(care.id);
        });
        std::erase_if(m_calls, [&](Call &call) {
            call.age += deltaTime;
            return call.age >= Call::Duration || !m_motions.contains(call.callerId) || !m_motions.contains(call.bornId);
        });

        for (auto &corpse: m_corpses) {
            AdvanceCorpse(corpse, deltaTime);
        }
        std::erase_if(m_corpses, IsGone);
    }

    void SceneState::clearCorpses() {
        m_corpses.clear();
    }
}
