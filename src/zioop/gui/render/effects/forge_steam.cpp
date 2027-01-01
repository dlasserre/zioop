#include "zioop/gui/render/effects/forge_steam.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge/golem.hpp"
#include "zioop/gui/render/effects/forge/golem_fire.hpp"
#include "zioop/gui/render/effects/forge/golem_steam.hpp"
#include "zioop/gui/render/placement.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr std::array<Furnace, 4> levels{{
            {.puffs = 4, .puff = 0.10f, .halo = 0.55f, .embers = 0, .reach = 0.40f, .blow = 0.16f, .sparks = 14},
            {.puffs = 5, .puff = 0.12f, .halo = 0.70f, .embers = 3, .reach = 0.50f, .blow = 0.22f, .sparks = 24},
            {.puffs = 6, .puff = 0.14f, .halo = 0.85f, .embers = 7, .reach = 0.62f, .blow = 0.29f, .sparks = 38},
            {.puffs = 7, .puff = 0.17f, .halo = 1.00f, .embers = 14, .reach = 0.75f, .blow = 0.37f, .sparks = 56}
        }};

        void place(Golem &golem, const scene::AgentMotion &motion, Vector3 feet) {
            const auto &body = *motion.body;
            feet.y += body.baseY * motion.growth;
            const Matrix world = MatrixMultiply(body.model.transform,
                                                PlacementTransform(feet, motion.facing, body.scale * motion.growth));
            const auto at = [&](const int bone) {
                const Vector3 rest = body.model.bindPose[bone].translation;
                return Vector3Transform(Vector3Transform(rest, body.model.meshes[0].boneMatrices[bone]), world);
            };
            std::ranges::transform(body.forge.steam, golem.steam.begin(), at);
            golem.heart = at(body.forge.heart);
            golem.fist = at(body.forge.fist);
            golem.mouth = at(body.forge.mouth);
            golem.height = body.height * motion.growth;
            golem.forward = {std::sin(motion.facing * DEG2RAD), 0.0f, std::cos(motion.facing * DEG2RAD)};
        }
    }

    int ForgeLevel(const scene::AgentMotion &motion) {
        if (!motion.body || motion.body->forge.mouth < 0) {
            return 0;
        }
        const int level = static_cast<int>(motion.level) - (motion.evolution ? 1 : 0);
        return std::clamp(level, 1, static_cast<int>(levels.size()));
    }

    float ForgeCharge(const scene::AgentMotion &motion) {
        const float time = AttackTime(motion);
        return Ramp(time, 0.02f, Golem::STRIKE_START - 0.05f) * (1.0f - Ramp(time, Golem::STRIKE_END - 0.05f, Golem::STRIKE_END + 0.18f));
    }

    float ForgeStrike(const scene::AgentMotion &motion) {
        const float time = AttackTime(motion);
        return Ramp(time, Golem::STRIKE_START - 0.01f, Golem::STRIKE_START + 0.02f) * (1.0f - Ramp(time, Golem::STRIKE_START + 0.08f, Golem::STRIKE_END));
    }

    Vector3 ForgeTarget(const FrameView &view, const scene::AgentMotion &motion) {
        const auto &furnace = levels[static_cast<std::size_t>(std::max(ForgeLevel(motion), 1) - 1)];
        const float facing = motion.facing * DEG2RAD;
        const Vector3 ahead{std::sin(facing) * furnace.reach, 0.0f, std::cos(facing) * furnace.reach};
        Vector3 target = motion.aim.value_or(Vector3Add(motion.current, ahead));
        target.y = view.terrain.heightAt(target.x, target.z) + 0.20f;
        return target;
    }

    void DrawForge(const FrameView &view, const float night) {
        std::vector<Golem> golems;
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float strength) {
            if (ForgeLevel(motion) == 0 || strength <= 0.0f) {
                return;
            }
            view.creatures.setPose(*motion.body, FrameView::agentPose(motion));
            Golem golem{
                .target = ForgeTarget(view, motion),
                .walk = motion.animation == motion.body->walkAnimation ? 1.0f : 0.0f,
                .furnace = levels[static_cast<std::size_t>(ForgeLevel(motion) - 1)],
                .strength = strength,
                .time = AttackTime(motion),
                .charge = ForgeCharge(motion),
                .strike = ForgeStrike(motion),
                .seed = static_cast<int>(id) * 101
            };
            place(golem, motion, feet);
            golems.push_back(golem);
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
        if (golems.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const auto &golem: golems) {
            DrawGolemSteam(view, golem, night);
            DrawGolemShock(view, golem, night);
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &golem: golems) {
            DrawGolemFire(view, golem, night, false);
        }
        EndBlendMode();
        const AdditiveScope additive;
        for (const auto &golem: golems) {
            DrawGolemFire(view, golem, night, true);
        }
    }
}
