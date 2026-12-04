#include "zioop/gui/render/effects/agent_lights.hpp"

#include <raymath.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/effects/look.hpp"

import std;


namespace gui::render {
    std::generator<PointLight> AgentLights(const FrameView &view, const float night) {
        for (const auto &[id, motion]: view.scene.motions()) {
            const Color color = AgentColor(id);
            const Vector3 position{
                motion.current.x,
                view.terrain.heightAt(motion.current.x, motion.current.z) + 0.25f,
                motion.current.z
            };

            if (motion.ritual) {
                const float pulse = 0.75f + 0.25f * std::sin(motion.ritualTime * 6.0f);
                co_yield PointLight{
                    .position = Vector3Add(position, {0.0f, 0.35f, 0.0f}),
                    .color = Vector3Scale({0.75f, 0.45f, 1.0f}, (1.5f + 2.5f * night) * pulse),
                    .radius = 3.0f,
                    .priority = true
                };
            }

            if (motion.level >= 3) {
                co_yield PointLight{
                    .position = Vector3Add(position, {0.0f, 0.2f, 0.0f}),
                    .color = ColorVector(LevelColor(motion.level),
                                         (0.5f + 0.4f * static_cast<float>(motion.level - 3)) * (0.6f + 0.6f * night)),
                    .radius = 1.8f
                };
            }

            if (motion.burst > 0.0f) {
                const float fade = motion.burst / 1.5f;
                co_yield PointLight{
                    .position = Vector3Add(position, {0.0f, 0.5f, 0.0f}),
                    .color = Vector3Scale({1.0f, 0.85f, 0.45f}, 6.0f * fade * fade),
                    .radius = 5.0f,
                    .priority = true
                };
            }

            if (motion.lookTime >= 0.0f) {
                const float length = LookLength(motion.level);
                const float extend = std::min(motion.lookTime / 0.25f, 1.0f);
                const Vector3 eye = EyePosition(view, motion);
                co_yield PointLight{
                    .position = Vector3Add(eye, Vector3Scale(motion.lookDirection, length * 0.6f * extend)),
                    .color = Vector3Scale({
                        0.35f + 0.65f * static_cast<float>(color.r) / 255.0f,
                        0.35f + 0.65f * static_cast<float>(color.g) / 255.0f,
                        0.35f + 0.65f * static_cast<float>(color.b) / 255.0f
                    }, (1.2f + 2.0f * night) * LookFade(motion.lookTime)),
                    .radius = length + 0.8f
                };
            }

            if (night < 0.05f) {
                continue;
            }
            co_yield PointLight{
                .position = position,
                .color = Vector3Scale({
                    static_cast<float>(color.r) / 255.0f,
                    static_cast<float>(color.g) / 255.0f,
                    static_cast<float>(color.b) / 255.0f
                }, 0.9f * night),
                .radius = 1.4f
            };
        }
    }
}
