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
    void drawCombatEffects(const FrameView &view, const float night) {
        const std::vector<Impact> impacts = findImpacts(view);
        const std::vector<Healing> healings = findHealings(view);
        const auto &calls = view.scene.calls();
        if (impacts.empty() && healings.empty() && calls.empty()) {
            return;
        }
        const auto drawShining = [&](const bool light) {
            const Lightning lightning(view, light);
            for (const Impact &impact: impacts) {
                drawShock(view, impact, light);
                if (impact.weapon == scene::Weapon::Claws) {
                    drawSlashes(view, impact, light);
                } else {
                    drawFlash(view, impact, light);
                }
                if (impact.weapon == scene::Weapon::Glow) {
                    drawBloom(view, impact, light);
                }
                if (impact.weapon == scene::Weapon::Lightning) {
                    drawLeftArcs(lightning, impact);
                }
            }
            for (const Healing &healing: healings) {
                drawHealingRibbons(view, healing, light);
            }
            for (const scene::Call &call: calls) {
                drawCall(view, call, light);
            }
        };

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const Impact &impact: impacts) {
            drawImpactDust(view, impact, night);
            if (impact.weapon == scene::Weapon::Iron) {
                drawDentSteam(view, impact, night);
            }
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const Impact &impact: impacts) {
            drawImpactClods(view, impact, night);
            if (impact.weapon == scene::Weapon::Claws) {
                drawSplinters(view, impact);
            }
        }
        drawShining(false);
        EndBlendMode();

        view.terrain.flames().begin(view.elapsed);
        for (const Impact &impact: impacts) {
            if (impact.weapon == scene::Weapon::Fire) {
                drawLickingFlames(view, impact);
            }
        }
        view.terrain.flames().end();

        const AdditiveScope additive;
        drawShining(true);
        for (const Impact &impact: impacts) {
            if (impact.weapon == scene::Weapon::Glow) {
                drawPollen(view, impact);
            }
        }
        for (const Healing &healing: healings) {
            drawHealingGlow(view, healing, night);
        }
    }

    std::generator<PointLight> combatLights(const FrameView &view, const float night) {
        const float power = 0.45f + 0.75f * night;
        for (const scene::Blow &blow: view.scene.blows()) {
            const float strength = 2.4f * wave(blow.age, -0.01f, 0.01f, 0.05f, 0.30f);
            if (strength > 0.01f) {
                const Vector3 feet{blow.place.x, view.terrain.heightAt(blow.place.x, blow.place.z), blow.place.z};
                co_yield PointLight{
                    .position = Vector3Subtract(Vector3Add(feet, {0.0f, blow.height * 0.6f, 0.0f}), Vector3Scale(blow.direction, 0.25f)),
                    .color = colorVector(lookOf(blow.weapon).color, strength * power),
                    .radius = 1.5f + 0.2f * static_cast<float>(blow.level),
                    .priority = true
                };
            }
        }
        for (const Healing &healing: findHealings(view)) {
            co_yield PointLight{
                .position = Vector3Add(healing.feet, {0.0f, healing.height * 0.6f, 0.0f}),
                .color = colorVector(Healing::Water, 1.5f * power * wave(healing.age, 0.0f, 0.5f, 1.2f, 1.95f)),
                .radius = 1.7f,
                .priority = true
            };
        }
        for (const scene::Call &call: view.scene.calls()) {
            const Vector3 place = view.scene.motions().at(call.callerId).current;
            co_yield PointLight{
                .position = {place.x, view.terrain.heightAt(place.x, place.z) + 0.35f, place.z},
                .color = colorVector(teamColor(call.teamId), 1.6f * power * wave(call.age, 0.0f, 0.35f, 0.8f, 1.6f)),
                .radius = 1.8f,
                .priority = true
            };
        }
    }
}
