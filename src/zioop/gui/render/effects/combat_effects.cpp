#include "zioop/gui/render/effects/combat_effects.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/combat/healing.hpp"
#include "zioop/gui/render/effects/combat/impact.hpp"
#include "zioop/gui/render/effects/combat/impact_debris.hpp"
#include "zioop/gui/render/effects/combat/impact_flash.hpp"
#include "zioop/gui/render/effects/combat/petal_bloom.hpp"
#include "zioop/gui/render/effects/combat/reinforcement.hpp"
#include "zioop/gui/render/effects/combat/wounds.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/lightning.hpp"
#include "zioop/gui/render/palette.hpp"

import std;

namespace gui::render {
    void DrawCombatEffects(const FrameView &view, const float night) {
        const std::vector<Impact> impacts = FindImpacts(view);
        const std::vector<Healing> healings = FindHealings(view);
        const auto &calls = view.scene.calls();
        if (impacts.empty() && healings.empty() && calls.empty()) {
            return;
        }
        const auto drawShining = [&](const bool light) {
            const Lightning lightning(view, light);
            for (const Impact &impact: impacts) {
                DrawShock(view, impact, light);
                if (impact.weapon == scene::Weapon::Claws) {
                    DrawSlashes(view, impact, light);
                } else {
                    DrawFlash(view, impact, light);
                }
                if (impact.weapon == scene::Weapon::Glow) {
                    DrawBloom(view, impact, light);
                }
                if (impact.weapon == scene::Weapon::Lightning) {
                    DrawLeftArcs(lightning, impact);
                }
            }
            for (const Healing &healing: healings) {
                DrawHealingRibbons(view, healing, light);
            }
            for (const scene::Call &call: calls) {
                DrawCall(view, call, light);
            }
        };

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const Impact &impact: impacts) {
            DrawImpactDust(view, impact, night);
            if (impact.weapon == scene::Weapon::Iron) {
                DrawDentSteam(view, impact, night);
            }
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const Impact &impact: impacts) {
            DrawImpactClods(view, impact, night);
            if (impact.weapon == scene::Weapon::Claws) {
                DrawSplinters(view, impact);
            }
        }
        drawShining(false);
        EndBlendMode();

        view.terrain.flames().begin(view.elapsed);
        for (const Impact &impact: impacts) {
            if (impact.weapon == scene::Weapon::Fire) {
                DrawLickingFlames(view, impact);
            }
        }
        view.terrain.flames().end();

        const AdditiveScope additive;
        drawShining(true);
        for (const Impact &impact: impacts) {
            if (impact.weapon == scene::Weapon::Glow) {
                DrawPollen(view, impact);
            }
        }
        for (const Healing &healing: healings) {
            DrawHealingGlow(view, healing, night);
        }
    }

    std::generator<PointLight> CombatLights(const FrameView &view, const float night) {
        const float power = 0.45f + 0.75f * night;
        for (const scene::Blow &blow: view.scene.blows()) {
            const float strength = 2.4f * Wave(blow.age, -0.01f, 0.01f, 0.05f, 0.30f);
            if (strength > 0.01f) {
                const Vector3 feet{blow.place.x, view.terrain.heightAt(blow.place.x, blow.place.z), blow.place.z};
                co_yield PointLight{
                    .position = Vector3Subtract(Vector3Add(feet, {0.0f, blow.height * 0.6f, 0.0f}), Vector3Scale(blow.direction, 0.25f)),
                    .color = ColorVector(LookOf(blow.weapon).color, strength * power),
                    .radius = 1.5f + 0.2f * static_cast<float>(blow.level),
                    .priority = true
                };
            }
        }
        for (const Healing &healing: FindHealings(view)) {
            co_yield PointLight{
                .position = Vector3Add(healing.feet, {0.0f, healing.height * 0.6f, 0.0f}),
                .color = ColorVector(Healing::WATER, 1.5f * power * Wave(healing.age, 0.0f, 0.5f, 1.2f, 1.95f)),
                .radius = 1.7f,
                .priority = true
            };
        }
        for (const scene::Call &call: view.scene.calls()) {
            const Vector3 place = view.scene.motions().at(call.callerId).current;
            co_yield PointLight{
                .position = {place.x, view.terrain.heightAt(place.x, place.z) + 0.35f, place.z},
                .color = ColorVector(TeamColor(call.teamId), 1.6f * power * Wave(call.age, 0.0f, 0.35f, 0.8f, 1.6f)),
                .radius = 1.8f,
                .priority = true
            };
        }
    }
}
