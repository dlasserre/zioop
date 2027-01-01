#include "zioop/gui/render/effects/ritual_effect.hpp"

#include <raymath.h>
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/world/noise.hpp"

import std;


namespace gui::render {
    void drawRitualEffects(const FrameView &view) {
        const bool active = std::ranges::any_of(view.scene.motions() | std::views::values, [](const scene::AgentMotion &motion) {
            return motion.ritual || motion.burst > 0.0f;
        });
        if (!active) {
            return;
        }

        constexpr Color violet{180, 110, 255, 255};
        constexpr Color gold{255, 210, 120, 255};
        constexpr Vector3 axis{1.0f, 0.0f, 0.0f};

        const AdditiveScope additive;

        for (const auto &[id, motion]: view.scene.motions()) {
            const Vector3 base{
                motion.current.x,
                view.terrain.heightAt(motion.current.x, motion.current.z) + 0.06f,
                motion.current.z
            };

            if (motion.ritual) {
                const float time = motion.ritualTime;
                const float appear = std::min(time / 0.8f, 1.0f);
                const float pulse = 0.75f + 0.25f * std::sin(time * 6.0f);

                for (int ring = 0; ring < 3; ++ring) {
                    const float radius = (0.22f + 0.1f * static_cast<float>(ring)) * appear;
                    for (int line = 0; line < 3; ++line) {
                        DrawCircle3D(base, radius + 0.004f * static_cast<float>(line), axis, 90.0f,
                                     Fade(ring == 1 ? gold : violet, 0.8f * pulse));
                    }
                }

                for (int k = 0; k < 8; ++k) {
                    const float angle = time * 1.5f + static_cast<float>(k) * 2.0f * PI / 8.0f;
                    const Vector3 rune{
                        base.x + std::cos(angle) * 0.32f * appear,
                        base.y + 0.02f,
                        base.z + std::sin(angle) * 0.32f * appear
                    };
                    DrawBillboard(view.camera, view.assets.glow(), rune, 0.08f, Fade(gold, 0.9f * pulse));
                }

                DrawCylinder(base, 0.16f * appear, 0.04f * appear, 1.6f * appear, 16, Fade(violet, 0.18f * pulse));
                DrawCylinder(base, 0.07f * appear, 0.02f, 2.2f * appear, 12, Fade(gold, 0.22f * pulse));

                for (int k = 0; k < 14; ++k) {
                    const float offset = static_cast<float>(k) / 14.0f;
                    const float life = std::fmod(time * 0.6f + offset, 1.0f);
                    const float angle = life * 4.0f * PI + offset * 2.0f * PI;
                    const float radius = 0.3f * (1.0f - life * 0.7f);
                    const Vector3 particle{
                        base.x + std::cos(angle) * radius,
                        base.y + life * 1.4f,
                        base.z + std::sin(angle) * radius
                    };
                    DrawBillboard(view.camera, view.assets.glow(), particle, 0.09f * (1.0f - life * 0.5f),
                                  Fade(k % 2 == 0 ? violet : gold, (1.0f - life) * 0.9f * appear));
                }

                DrawBillboard(view.camera, view.assets.glow(), Vector3Add(base, {0.0f, 0.25f, 0.0f}),
                              0.9f * pulse, Fade(violet, 0.35f * appear));
            }

            if (motion.burst > 0.0f) {
                const float progress = 1.0f - motion.burst / 1.5f;
                const float fade = 1.0f - progress;

                for (int ring = 0; ring < 3; ++ring) {
                    DrawCircle3D(base, 0.2f + progress * (2.0f + 0.3f * static_cast<float>(ring)), axis, 90.0f,
                                 Fade(gold, fade * (0.9f - 0.25f * static_cast<float>(ring))));
                }

                DrawBillboard(view.camera, view.assets.glow(), Vector3Add(base, {0.0f, 0.35f, 0.0f}),
                              0.6f + progress * 2.5f, Fade(gold, fade * fade));

                for (int k = 0; k < 20; ++k) {
                    const float spread = world::hash01(static_cast<int>(id), k, 907);
                    const float rise = world::hash01(static_cast<int>(id), k, 911);
                    const float angle = static_cast<float>(k) * 2.39996f;
                    const Vector3 spark{
                        base.x + std::cos(angle) * progress * 0.9f * spread,
                        base.y + progress * 1.8f * (0.5f + rise),
                        base.z + std::sin(angle) * progress * 0.9f * spread
                    };
                    DrawBillboard(view.camera, view.assets.glow(), spark, 0.1f, Fade(k % 3 == 0 ? violet : gold, fade));
                }
            }
        }
    }
}
