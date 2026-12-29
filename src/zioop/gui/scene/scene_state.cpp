#include "zioop/gui/scene/scene_state.hpp"

import std;


namespace gui::scene {
    static constexpr float BlastArrival = 0.33f; // A bite is felt at once, fire and lightning have to reach their target.

    void SceneState::apply(const MatrixSnapshot &previous, const MatrixSnapshot &next,
                           const assets::AssetLibrary &assets) {
        std::set<std::pair<std::size_t, std::size_t> > attackCells;
        std::vector<std::pair<std::size_t, std::size_t>> attacks;

        const bool sameBoard = previous.width == next.width && previous.height == next.height;
        if (!sameBoard) {
            m_gifts.clear();
        }
        m_harvest.apply(previous, next);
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
                    motion.burst = 1.5f;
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
            motion.level = agent.level;
            motion.ritual = agent.ritual;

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
            const bool blast = attacker.body->fire.mouth >= 0 || attacker.body->bolt.mouth >= 0;
            victim->second.hitDelay = blast ? BlastArrival : 0.0f;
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

        for (auto &corpse: m_corpses) {
            AdvanceCorpse(corpse, deltaTime);
        }
        std::erase_if(m_corpses, IsGone);
    }

    void SceneState::clearCorpses() {
        m_corpses.clear();
    }
}
