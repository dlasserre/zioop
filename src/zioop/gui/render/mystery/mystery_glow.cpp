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
    void DrawMysteryGlow(const FrameView &view, const float night) {
        if (view.scene.boxes().empty()) {
            return;
        }
        const AdditiveScope additive;
        rlDisableBackfaceCulling();
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = StyleOf(box);
            const Matrix world = BoxTransform(view, box);
            const Vector3 ground = GroundOf(world);
            SetBoxPose(view, box);
            const Vector3 core = CoreOf(view, box, world);
            const float eye = 0.72f + 0.28f * night;

            if (box.clip == BoxClip::Spawn) {
                DrawSpawnLight(view, box, ground, core);
            }
            const float calm = box.clip == BoxClip::Spawn ? Ramp(box.age, 1.8f, 2.5f) : box.clip == BoxClip::Despawn ? 1.0f - Ramp(box.age, 0.0f, 0.5f) : 1.0f;
            if (calm > 0.0f) {
                DrawIdleLight(view, box, ground, core, calm * eye);
            }
            if (box.clip == BoxClip::Open) {
                DrawLeakingLight(view, box, core);
            }
            if (const float opened = Opened(box); opened > 0.0f) {
                DrawOpenLight(view, box, core, opened * eye);
            }
            if (box.clip == BoxClip::Despawn) {
                DrawClosingLight(view, box, ground, core);
            }
            DrawGiftLight(view, box, world, ground);

            const float since = SinceBurst(box);
            const float flash = FadingFlash(since, 6.0f) * force * eye;
            if (flash > 0.01f) {
                DrawGlow(view, core, 1.5f + since, color, 0.75f * flash);
                DrawGlow(view, core, 0.7f, pale, 0.8f * flash);
            }
            DrawShockRing(view, ground, 0.55f + 0.45f * force, since, 0.8f, color, force);
            DrawSparkBurst(view, core, sparks, 0.45f + 0.30f * force, 0.55f + 0.25f * force, since, 1.0f, 41, color, pale);
        }
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling();
    }

    void CollectMysteryLights(const FrameView &view, const float night, std::vector<PointLight> &lights) {
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = StyleOf(box);
            const Matrix world = BoxTransform(view, box);
            SetBoxPose(view, box);
            const Vector3 core = CoreOf(view, box, world);
            const float day = 0.35f + 0.65f * night;
            const float flash = FadingFlash(SinceBurst(box), 4.0f) * force;
            const float building = box.clip == BoxClip::Spawn ? Wave(box.age, 0.1f, 0.7f, 1.6f, 2.2f) : 0.0f;
            const float power = day * (Awake(box) * (0.8f + 0.7f * Opened(box)) + 0.6f * building) + 2.2f * flash;
            lights.push_back({
                .position = {core.x, std::max(core.y, GroundOf(world).y + 0.25f), core.z},
                .color = ColorVector(color, power),
                .radius = 2.0f + 0.5f * Opened(box) + 1.2f * std::min(flash, 1.0f),
                .priority = true
            });

            int flying = 0;
            for (std::size_t i = 0; i < box.gifts.size() && flying < 3; ++i) {
                const float age = box.giftAge(i);
                const float shine = std::max(0.8f * GiftSize(age), 1.6f * FadingFlash(age - CAUGHT_AT, 4.0f));
                if (age > 0.12f && shine > 0.03f) {
                    lights.push_back({
                        .position = GiftPlace(view, box, world, i, std::min(age, CAUGHT_AT)),
                        .color = ColorVector(GiftColor(box.gifts[i]), day * shine),
                        .radius = 1.1f,
                        .priority = true
                    });
                    ++flying;
                }
            }
        }
    }
}
