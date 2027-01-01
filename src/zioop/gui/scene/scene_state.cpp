#include "zioop/gui/scene/scene_state.hpp"

import std;

namespace gui::scene {
    namespace {
        void chooseBody(AgentMotion &motion, const assets::ModelRender &look, const bool levelUp) {
            if (levelUp && &look != motion.body) {
                motion.evolution = &look;
            } else if (motion.evolution != &look) {
                motion.body = &look;
                motion.evolution = nullptr;
            }
        }

        void appear(AgentMotion &motion, const AgentView &agent, const bool sameBoard) {
            motion.from = agent.position;
            motion.target = agent.position;
            motion.current = agent.position;
            motion.actionCount = agent.actionCount;
            motion.attackCount = agent.attackCount;
            motion.age = sameBoard ? 0.0f : BirthDuration;
            motion.lookCount = agent.lookCount;
        }

        void moveTo(AgentMotion &motion, const Vector3 target) {
            if (target.x == motion.target.x && target.y == motion.target.y && target.z == motion.target.z) {
                return;
            }
            const float dx = target.x - motion.current.x;
            const float dz = target.z - motion.current.z;
            if (dx != 0.0f || dz != 0.0f) {
                motion.rotation = std::atan2(dx, dz) * RAD2DEG;
            }
            motion.from = motion.current;
            motion.target = target;
            motion.elapsed = 0.0f;
        }

        void lookAround(AgentMotion &motion, const AgentView &agent) {
            if (!agent.lookDirection || agent.lookCount == motion.lookCount) {
                return;
            }
            motion.lookCount = agent.lookCount;
            motion.lookDirection = LookVector(*agent.lookDirection);
            motion.lookTime = 0.0f;
            motion.rotation = std::atan2(motion.lookDirection.x, motion.lookDirection.z) * RAD2DEG;
        }
    }

    void SceneState::apply(const MatrixSnapshot &previous, const MatrixSnapshot &next,
                           const assets::AssetLibrary &assets) {
        Changes changes{.sameBoard = previous.width == next.width && previous.height == next.height};
        if (!changes.sameBoard) {
            m_events.clear();
        }
        m_harvest.apply(previous, next);
        m_boxes.apply(previous, next);
        for (const auto &[id, agent]: next.agents) {
            followAgent(id, agent, previous, assets, changes);
            if (changes.sameBoard) {
                noticeGift(id, agent, previous, next);
            }
        }

        faceTargets(changes.attacks);
        m_events.addBlows(m_motions, changes.attacks, previous, next);
        if (changes.sameBoard) {
            m_events.addCalls(m_motions, changes.callers, std::move(changes.born), next);
        }
        removeMissing(previous, next, changes);
    }

    void SceneState::followAgent(const std::size_t id, const AgentView &agent, const MatrixSnapshot &previous,
                                 const assets::AssetLibrary &assets, Changes &changes) {
        auto [it, inserted] = m_motions.try_emplace(id);
        AgentMotion &motion = it->second;
        const bool levelUp = !inserted && motion.level > 0 && agent.level > motion.level;
        chooseBody(motion, assets.agent(agent.model, agent.level), levelUp);

        if (inserted) {
            appear(motion, agent, changes.sameBoard);
            if (changes.sameBoard) {
                changes.born.push_back(id);
            }
        } else {
            moveTo(motion, agent.position);
            noticeAction(id, agent, motion, previous, changes);
            if (levelUp) {
                PlayOnce(motion, motion.body->levelUpAnimation);
                motion.burst = BurstDuration;
            }
            lookAround(motion, agent);
        }
        if (agent.health >= agent.maxHealth) {
            CloseWounds(motion);
        }
        motion.level = agent.level;
        motion.ritual = agent.ritual;
        motion.thinking = agent.thinking;
        motion.speaking = !agent.message.empty();
    }

    void SceneState::noticeAction(const std::size_t id, const AgentView &agent, AgentMotion &motion,
                                  const MatrixSnapshot &previous, Changes &changes) {
        if (agent.actionCount != motion.actionCount) {
            motion.actionCount = agent.actionCount;
            if (agent.action == "ATTACK") {
                changes.attackCells.insert({agent.x, agent.y});
            } else if (agent.action == "INVOCATION") {
                changes.callers.push_back(id);
            } else if (agent.action == "HEAL") {
                const auto before = previous.agents.find(id);
                m_events.addCare(id, before != previous.agents.end() ? before->second.health : agent.health, agent);
            }
            PlayOnce(motion, ActionAnimation(*motion.body, agent.action));
        }

        if (agent.attackTarget && agent.attackCount != motion.attackCount) {
            motion.attackCount = agent.attackCount;
            changes.attackCells.insert({agent.x, agent.y});
            changes.attacks.emplace_back(id, *agent.attackTarget);
        }
    }

    void SceneState::noticeGift(const std::size_t id, const AgentView &agent, const MatrixSnapshot &previous,
                                const MatrixSnapshot &next) {
        const auto before = previous.agents.find(id);
        if (!agent.give || !next.agents.contains(agent.give->targetId) || before == previous.agents.end()) {
            return;
        }
        const auto &last = before->second.give;
        if (agent.give->count > (last ? last->count : 0)) {
            m_events.addGift({m_motions.at(id).current, agent.give->targetId, agent.give->resource});
        }
    }

    void SceneState::faceTargets(const Attacks &attacks) {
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
    }

    void SceneState::removeMissing(const MatrixSnapshot &previous, const MatrixSnapshot &next, const Changes &changes) {
        constexpr std::size_t MAX_CORPSES = 64;
        for (auto it = m_motions.begin(); it != m_motions.end();) {
            if (next.agents.contains(it->first)) {
                ++it;
                continue;
            }
            const auto known = previous.agents.find(it->first);
            if (known != previous.agents.end() && changes.sameBoard) {
                AgentMotion &motion = it->second;
                const bool killed = changes.attackCells.contains({known->second.x, known->second.y}) ||
                                    std::ranges::contains(changes.attacks | std::views::values, it->first);
                const float delay = killed ? std::max(motion.hitDelay, 0.0f) : 0.0f;
                motion.hitDelay = -1.0f;
                m_corpses.push_back({
                    .id = it->first,
                    .teamId = known->second.teamId,
                    .motion = motion,
                    .peaceful = !killed,
                    .age = -delay
                });
                if (m_corpses.size() > MAX_CORPSES) {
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

        m_events.update(deltaTime, m_motions);

        for (auto &corpse: m_corpses) {
            AdvanceCorpse(corpse, deltaTime);
        }
        std::erase_if(m_corpses, IsGone);
    }

    void SceneState::clearCorpses() {
        m_corpses.clear();
    }
}
