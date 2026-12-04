#include "zioop/gui/scene/scene_state.hpp"

import std;


namespace gui::scene {
    void SceneState::apply(const MatrixSnapshot &previous, const MatrixSnapshot &next,
                           const assets::ModelRender &model) {
        std::set<std::pair<std::size_t, std::size_t> > attackCells;
        std::vector<std::pair<std::size_t, std::size_t>> attacks;

        for (const auto &[id, agent]: next.agents) {
            auto [it, inserted] = m_motions.try_emplace(id);
            auto &motion = it->second;

            if (inserted) {
                motion.from = agent.position;
                motion.target = agent.position;
                motion.current = agent.position;
                motion.actionCount = agent.actionCount;
                motion.attackCount = agent.attackCount;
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
                    motion.frame = 0;
                    motion.animationTimer = 0.0f;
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

                if (motion.level > 0 && agent.level > motion.level) {
                    PlayOnce(motion, model.levelUpAnimation);
                    motion.burst = 1.5f;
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
                PlayOnce(attacker, model.attackAnimation);
                continue;
            }
            Face(attacker, attacker.target, victim->second.target);
            Face(victim->second, victim->second.target, attacker.target);
            PlayOnce(attacker, model.attackAnimation);
            PlayOnce(victim->second, model.hitAnimation);
        }

        constexpr std::size_t MaxCorpses = 64;
        for (auto it = m_motions.begin(); it != m_motions.end();) {
            if (next.agents.contains(it->first)) {
                ++it;
                continue;
            }
            const auto known = previous.agents.find(it->first);
            if (known != previous.agents.end() &&
                attackCells.contains({known->second.x, known->second.y})) {
                m_corpses.push_back({
                    .position = it->second.current,
                    .rotation = it->second.rotation
                });
                if (m_corpses.size() > MaxCorpses) {
                    m_corpses.erase(m_corpses.begin());
                }
            }
            it = m_motions.erase(it);
        }
    }

    void SceneState::update(const assets::ModelRender &model, const float deltaTime) {
        for (auto &motion: m_motions | std::views::values) {
            AdvanceMotion(motion, model, deltaTime);
        }

        for (auto &corpse: m_corpses) {
            AdvanceCorpse(corpse, model, deltaTime);
        }
    }

    void SceneState::clearCorpses() {
        m_corpses.clear();
    }
}
