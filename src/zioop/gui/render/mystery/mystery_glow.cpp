#include "zioop/gui/render/mystery/mystery_glow.hpp"

#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/mystery/box_glow.hpp"
#include "zioop/gui/render/mystery/box_pose.hpp"
#include "zioop/gui/render/mystery/box_timing.hpp"
#include "zioop/gui/render/mystery/light_shapes.hpp"
#include "zioop/gui/render/palette.hpp"

import std;

namespace gui::render {
    void drawMysteryGlow(const FrameView &view, const float night) {
        if (view.scene.boxes().empty()) {
            return;
        }
        const AdditiveScope additive;
        rlDisableBackfaceCulling();
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = styleOf(box);
            const Matrix world = boxTransform(view, box);
            const Vector3 ground = groundOf(world);
            setBoxPose(view, box);
            const Vector3 core = coreOf(view, box, world);
            const float eye = 0.72f + 0.28f * night;

            if (box.clip == BoxClip::Spawn) {
                drawSpawnLight(view, box, ground, core);
            }
            const float calm = box.clip == BoxClip::Spawn ? ramp(box.age, 1.8f, 2.5f) : box.clip == BoxClip::Despawn ? 1.0f - ramp(box.age, 0.0f, 0.5f) : 1.0f;
            if (calm > 0.0f) {
                drawIdleLight(view, box, ground, core, calm * eye);
            }
            if (box.clip == BoxClip::Open) {
                drawLeakingLight(view, box, core);
            }
            if (const float opening = opened(box); opening > 0.0f) {
                drawOpenLight(view, box, core, opening * eye);
            }
            if (box.clip == BoxClip::Despawn) {
                drawClosingLight(view, box, ground, core);
            }
            drawGiftLight(view, box, world, ground);

            const float since = sinceBurst(box);
            const float flash = fadingFlash(since, 6.0f) * force * eye;
            if (flash > 0.01f) {
                drawGlow(view, core, 1.5f + since, color, 0.75f * flash);
                drawGlow(view, core, 0.7f, pale, 0.8f * flash);
            }
            drawShockRing(view, ground, 0.55f + 0.45f * force, since, 0.8f, color, force);
            drawSparkBurst(view, core, sparks, 0.45f + 0.30f * force, 0.55f + 0.25f * force, since, 1.0f, 41, color, pale);
        }
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling();
    }

    void collectMysteryLights(const FrameView &view, const float night, std::vector<PointLight> &lights) {
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = styleOf(box);
            const Matrix world = boxTransform(view, box);
            setBoxPose(view, box);
            const Vector3 core = coreOf(view, box, world);
            const float day = 0.35f + 0.65f * night;
            const float flash = fadingFlash(sinceBurst(box), 4.0f) * force;
            const float building = box.clip == BoxClip::Spawn ? wave(box.age, 0.1f, 0.7f, 1.6f, 2.2f) : 0.0f;
            const float power = day * (awake(box) * (0.8f + 0.7f * opened(box)) + 0.6f * building) + 2.2f * flash;
            lights.push_back({
                .position = {core.x, std::max(core.y, groundOf(world).y + 0.25f), core.z},
                .color = colorVector(color, power),
                .radius = 2.0f + 0.5f * opened(box) + 1.2f * std::min(flash, 1.0f),
                .priority = true
            });

            int flying = 0;
            for (std::size_t i = 0; i < box.gifts.size() && flying < 3; ++i) {
                const float age = box.giftAge(i);
                const float shine = std::max(0.8f * giftSize(age), 1.6f * fadingFlash(age - CaughtAt, 4.0f));
                if (age > 0.12f && shine > 0.03f) {
                    lights.push_back({
                        .position = giftPlace(view, box, world, i, std::min(age, CaughtAt)),
                        .color = colorVector(giftColor(box.gifts[i]), day * shine),
                        .radius = 1.1f,
                        .priority = true
                    });
                    ++flying;
                }
            }
        }
    }
}
