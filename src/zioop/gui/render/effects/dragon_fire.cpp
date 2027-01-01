#include "zioop/gui/render/effects/dragon_fire.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/dragon/dragon.hpp"
#include "zioop/gui/render/effects/dragon/dragon_embers.hpp"
#include "zioop/gui/render/effects/dragon/dragon_flames.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/placement.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr std::array<Fierceness, 4> levels{{
            {.crest = 0.0f, .back = 0.0f, .embers = 0, .halo = 0.0f, .reach = 0.20f, .breath = 0.10f, .puffs = 7},
            {.crest = 0.17f, .back = 0.0f, .embers = 4, .halo = 0.10f, .reach = 0.42f, .breath = 0.17f, .puffs = 16},
            {.crest = 0.27f, .back = 0.13f, .embers = 9, .halo = 0.18f, .reach = 0.62f, .breath = 0.25f, .puffs = 22},
            {.crest = 0.38f, .back = 0.22f, .embers = 16, .halo = 0.26f, .reach = 0.82f, .breath = 0.33f, .puffs = 30}
        }};

        FirePoints place(const assets::ModelRender &body, Vector3 position, const float facing, const float growth) {
            position.y += body.baseY * growth;
            const Matrix world = MatrixMultiply(body.model.transform,
                                                PlacementTransform(position, facing, body.scale * growth));
            const auto at = [&](const int bone) {
                const Vector3 rest = body.model.bindPose[bone].translation;
                return Vector3Transform(Vector3Transform(rest, body.model.meshes[0].boneMatrices[bone]), world);
            };

            FirePoints points{.height = body.height * growth};
            std::ranges::transform(body.fire.crest, points.crest.begin(), at);
            std::ranges::transform(body.fire.back, points.back.begin(), at);
            std::ranges::transform(body.fire.nose, points.nose.begin(), at);
            points.mouth = at(body.fire.mouth);
            points.center = Vector3Lerp(points.crest[points.crest.size() - 2], points.crest.back(), 0.5f);
            points.forward = {std::sin(facing * DEG2RAD), 0.0f, std::cos(facing * DEG2RAD)};
            return points;
        }
    }

    int FireLevel(const scene::AgentMotion &motion) {
        if (!motion.body || motion.body->fire.mouth < 0) {
            return 0;
        }
        const int level = static_cast<int>(motion.level) - (motion.evolution ? 1 : 0);
        return std::clamp(level, 1, static_cast<int>(levels.size()));
    }

    float FireCharge(const scene::AgentMotion &motion) {
        const float time = AttackTime(motion);
        return Ramp(time, 0.04f, Dragon::BREATH_START) * (1.0f - Ramp(time, Dragon::BREATH_END - 0.05f, Dragon::BREATH_END + 0.2f));
    }

    float FireBreath(const scene::AgentMotion &motion) {
        const float time = AttackTime(motion);
        return Ramp(time, Dragon::BREATH_START, Dragon::BREATH_START + 0.08f) * (1.0f - Ramp(time, Dragon::BREATH_END, Dragon::BREATH_END + 0.16f));
    }

    void DrawDragonFire(const FrameView &view, const float night) {
        std::vector<Dragon> monsters;
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float strength) {
            if (FireLevel(motion) == 0 || strength <= 0.0f) {
                return;
            }
            view.creatures.setPose(*motion.body, FrameView::agentPose(motion));
            Fierceness fierceness = levels[static_cast<std::size_t>(FireLevel(motion) - 1)];
            fierceness.crest *= strength;
            fierceness.back *= strength;
            fierceness.halo *= strength;
            fierceness.embers = static_cast<int>(static_cast<float>(fierceness.embers) * strength);
            Dragon monster{
                .points = place(*motion.body, feet, motion.facing, motion.growth),
                .fierceness = fierceness,
                .time = AttackTime(motion),
                .charge = FireCharge(motion),
                .seed = static_cast<int>(id) * 101
            };
            if (motion.animation == motion.body->walkAnimation) {
                monster.points.wind = Vector3Scale(monster.points.forward, -0.55f);
            }
            monsters.push_back(monster);
        };
        for (const auto &[id, agent]: view.snapshot.agents) {
            if (const auto it = view.scene.motions().find(id); it != view.scene.motions().end()) {
                add(id, it->second, view.agentFeet(id, agent), Ramp(scene::Presence(it->second), 0.75f, 1.0f));
            }
        }
        for (const auto &corpse: view.scene.corpses()) {
            add(corpse.id, corpse.motion, view.corpseFeet(corpse),
                corpse.peaceful ? Ramp(scene::Presence(corpse), 0.4f, 1.0f) : 1.0f - Ramp(corpse.age, 0.0f, 0.6f));
        }
        if (monsters.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &monster: monsters) {
            DrawDragonSmoke(view, monster);
        }
        EndBlendMode();

        view.terrain.flames().begin(view.elapsed);
        for (const auto &monster: monsters) {
            if (monster.fierceness.crest > 0.0f) {
                DrawBurningBody(view, monster);
            }
            if (monster.time >= Dragon::BREATH_START) {
                DrawBreath(view, monster);
            }
        }
        view.terrain.flames().end();

        const AdditiveScope additive;
        for (const auto &monster: monsters) {
            DrawDragonEmbers(view, monster, night);
        }
    }
}
