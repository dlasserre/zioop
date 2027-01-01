#include "zioop/gui/render/effects/life/passage.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"
#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        std::vector<Vector3> bodyPoints(const FrameView &view, const scene::AgentMotion &motion, const Passage &passage) {
            const auto &body = *motion.body;
            if (!body.detailed) {
                std::vector<Vector3> points;
                for (int k = 0; k < 16; ++k) {
                    const Vector3 offset = Around(static_cast<float>(k) * 2.4f, 0.10f, passage.height * world::hash01(k, 0, 971));
                    points.push_back(Vector3Add(passage.feet, offset));
                }
                return points;
            }
            return BonePlaces(view, motion, passage.feet);
        }

        Passage describe(const scene::AgentMotion &motion, const std::size_t id, const std::size_t team, const Vector3 feet) {
            Passage passage{.height = motion.body->height * motion.growth, .feet = feet, .seed = static_cast<int>(id) * 101};
            if (const int fire = FireLevel(motion); fire > 0) {
                passage.element = Element::Fire;
                passage.level = fire;
                passage.color = {255, 150, 50, 255};
            } else if (const int storm = StormLevel(motion); storm > 0) {
                passage.element = Element::Storm;
                passage.level = storm;
                passage.color = {60, 240, 215, 255};
            } else if (const int forge = ForgeLevel(motion); forge > 0) {
                passage.element = Element::Forge;
                passage.level = forge;
                passage.color = {255, 165, 70, 255};
            } else if (const int lantern = LanternLevel(motion); lantern > 0) {
                passage.element = Element::Lantern;
                passage.level = lantern;
                passage.color = LanternGold;
            } else {
                passage.level = std::clamp(static_cast<int>(motion.level), 1, 4);
                passage.color = ColorBrightness(TeamColor(team), 0.25f);
            }
            return passage;
        }
    }

    std::vector<Passage> FindPassages(const FrameView &view) {
        std::vector<Passage> passages;
        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto it = view.scene.motions().find(id);
            if (it == view.scene.motions().end() || it->second.age >= scene::BirthDuration) {
                continue;
            }
            Passage passage = describe(it->second, id, agent.teamId, view.agentFeet(id, agent));
            passage.birth = true;
            passage.age = it->second.age;
            passage.presence = scene::Presence(it->second);
            passage.points = bodyPoints(view, it->second, passage);
            passages.push_back(std::move(passage));
        }
        for (const auto &corpse: view.scene.corpses()) {
            if (corpse.age < 0.0f || corpse.age >= scene::DeathDuration) {
                continue;
            }
            Passage passage = describe(corpse.motion, corpse.id, corpse.teamId, view.corpseFeet(corpse));
            passage.peaceful = corpse.peaceful;
            passage.age = corpse.age;
            passage.presence = scene::Presence(corpse);
            passage.points = bodyPoints(view, corpse.motion, passage);
            passages.push_back(std::move(passage));
        }
        return passages;
    }

    Particle FromBody(const Passage &passage, const int k, const float start, const float end, const float duration) {
        const auto chance = [&](const unsigned number) { return world::hash01(passage.seed + k, k, number); };
        const float leave = start + (end - start) * chance(977);
        const auto point = static_cast<std::size_t>(chance(983) * static_cast<float>(passage.points.size()));
        return {
            .origin = passage.points[std::min(point, passage.points.size() - 1)],
            .life = (passage.age - leave) / (duration * (0.7f + 0.3f * chance(991))),
            .random = chance(997),
            .turn = chance(1009) * 2.0f * PI
        };
    }
}
