#include "zioop/gui/world/trails/trails.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float STEP_LENGTH = 0.13f;
        constexpr float REST_DELAY = 0.35f;
        constexpr float REST_AGE = 1.5f;

        TrailTrace traceOf(const scene::AgentMotion &motion) {
            return render::FireLevel(motion) > 0 ? TrailTrace::Fire
                   : render::ForgeLevel(motion) > 0 ? TrailTrace::Earth
                   : render::StormLevel(motion) > 0 ? TrailTrace::Storm
                   : TrailTrace::Light;
        }

        int levelOf(const scene::AgentMotion &motion) {
            return std::clamp(static_cast<int>(motion.level) - (motion.evolution ? 1 : 0), 1, TrailStep::MAX_LEVEL);
        }
    }

    void Trails::settle(const std::size_t width, const std::size_t height) {
        m_steps.clear();
        m_clods.clear();
        m_walkers.clear();
        m_map.settle(width, height);
    }

    void Trails::update(const float deltaTime, const render::FrameView &view) {
        for (TrailStep &step: m_steps) {
            step.age += deltaTime;
        }
        std::erase_if(m_steps, [](const TrailStep &step) { return step.age > TrailStep::DURATION; });
        m_clods.update(deltaTime);

        std::erase_if(m_walkers, [&](const auto &walker) { return !view.snapshot.agents.contains(walker.first); });
        for (const auto &[id, agent]: view.snapshot.agents) {
            const Vector3 feet = view.agentFeet(id, agent);
            m_walkers.try_emplace(id, feet);
            const auto motion = view.scene.motions().find(id);
            if (motion != view.scene.motions().end() && motion->second.body != nullptr) {
                walk(id, feet, motion->second, deltaTime, view.terrain);
            }
        }
    }

    void Trails::walk(const std::size_t id, const Vector3 feet, const scene::AgentMotion &motion, const float deltaTime, const Terrain &terrain) {
        Walker &walker = m_walkers.at(id);
        const Vector2 way{feet.x - walker.last.x, feet.z - walker.last.z};
        const float distance = Vector2Length(way);
        if (distance > 1.5f) {
            walker.last = feet;
            return;
        }
        const Vector3 start = walker.last;
        const auto count = static_cast<int>(distance / STEP_LENGTH);
        const TrailTrace trace = traceOf(motion);
        const float size = std::clamp(motion.body->height * motion.growth / 0.62f, 0.5f, 1.2f);
        const int level = levelOf(motion);
        for (int i = 1; i <= count; ++i) {
            const Vector3 place = Vector3Lerp(start, feet, static_cast<float>(i) * STEP_LENGTH / distance);
            TrailStep step{.trace = trace, .place = place, .last = walker.last, .size = size, .level = level, .seed = m_nextSeed++, .owner = id};
            if (trace == TrailTrace::Fire) {
                const float side = size * step.grow(0.08f, 0.15f) * (walker.left ? -1.0f : 1.0f) / distance;
                step.place = {place.x - way.y * side, place.y, place.z + way.x * side};
            }
            m_steps.push_back(step);
            if (trace == TrailTrace::Earth) {
                m_clods.throwFrom(step, terrain);
            }
            walker = {place, !walker.left};
        }
        walker.still += deltaTime;
        holdGround({.trace = trace, .place = feet, .last = walker.last, .size = size, .level = level, .seed = m_nextSeed, .owner = id, .rest = true},
                   walker.still > REST_DELAY);
    }

    void Trails::holdGround(const TrailStep &here, const bool still) {
        const auto ground = std::ranges::find_if(m_steps, [&](const TrailStep &step) {
            return step.rest && step.owner == here.owner && Vector3Distance(step.place, here.place) < 0.5f;
        });
        if (ground != m_steps.end()) {
            ground->age = std::min(ground->age, REST_AGE);
            ground->size = here.size;
            ground->level = here.level;
        } else if (still) {
            m_steps.push_back(here);
            ++m_nextSeed;
        }
    }

    void Trails::collectLights(std::vector<render::PointLight> &lights, const float night) const {
        for (const TrailStep &step: m_steps) {
            if ((step.seed % 4 != 0 && !step.rest) || step.trace == TrailTrace::Earth) {
                continue;
            }
            const float flicker = 0.75f + 0.25f * std::sin(step.age * 21.0f + static_cast<float>(step.seed));
            const auto [color, strength] = step.trace == TrailTrace::Fire
                                               ? std::pair{Vector3{1.0f, 0.36f, 0.07f}, 1.3f * flicker * (1.0f - render::Ramp(step.age, 0.5f, 2.4f))}
                                               : step.trace == TrailTrace::Storm
                                               ? std::pair{Vector3{0.10f, 0.75f, 1.0f}, 1.2f * flicker * (1.0f - render::Ramp(step.age, 0.2f, 2.0f))}
                                               : std::pair{Vector3{0.05f, 0.70f, 1.0f}, 0.6f * (1.0f - render::Ramp(step.age, 0.5f, 3.2f))};
            if (strength > 0.02f) {
                lights.push_back({
                    .position = {step.place.x, step.place.y + 0.12f, step.place.z},
                    .color = Vector3Scale(color, strength * step.grow(0.5f, 1.6f) * (0.25f + 0.75f * night)),
                    .radius = step.grow(0.6f, 1.4f)
                });
            }
        }
    }
}
