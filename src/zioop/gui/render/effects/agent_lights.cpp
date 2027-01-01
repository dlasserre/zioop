#include "zioop/gui/render/effects/agent_lights.hpp"

#include <raymath.h>

#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"
#include "zioop/gui/render/effects/look.hpp"

import std;


namespace gui::render {
    std::generator<PointLight> AgentLights(const FrameView &view, const float night) {
        for (const auto &[id, motion]: view.scene.motions()) {
            const Color color = AgentColor(id);
            const float presence = scene::Presence(motion);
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

            if (const int fire = FireLevel(motion); fire > 0) {
                const float strength = static_cast<float>(fire - 1);
                const float clock = view.elapsed + static_cast<float>(id) * 1.7f;
                const float flicker = 0.86f + 0.09f * std::sin(clock * 11.0f) + 0.05f * std::sin(clock * 27.0f);
                if (fire >= 2) {
                    co_yield PointLight{
                        .position = Vector3Add(position, {0.0f, motion.body->height * 0.75f, 0.0f}),
                        .color = Vector3Scale({1.0f, 0.46f, 0.15f}, strength * (0.25f + 0.65f * night) * flicker * presence),
                        .radius = 1.2f + 0.35f * strength
                    };
                }
                if (const float breath = FireBreath(motion); breath > 0.0f) {
                    const float facing = motion.facing * DEG2RAD;
                    const float ahead = 0.35f + 0.15f * strength;
                    co_yield PointLight{
                        .position = Vector3Add(position, {std::sin(facing) * ahead, 0.15f, std::cos(facing) * ahead}),
                        .color = Vector3Scale({1.0f, 0.50f, 0.16f}, (0.7f + 0.45f * strength) * breath * flicker),
                        .radius = 1.6f + 0.5f * strength,
                        .priority = true
                    };
                }
            } else if (const int storm = StormLevel(motion); storm > 0) {
                const auto strength = static_cast<float>(storm);
                const float clock = view.elapsed + static_cast<float>(id) * 1.7f;
                const float flicker = 0.85f + 0.15f * std::sin(clock * 9.0f) * std::sin(clock * 31.0f);
                co_yield PointLight{
                    .position = Vector3Add(position, {0.0f, motion.body->height * 0.85f, 0.0f}),
                    .color = Vector3Scale({0.12f, 0.46f, 1.0f}, strength * (0.08f + 0.34f * night) * flicker * presence),
                    .radius = 1.0f + 0.35f * strength
                };
                if (const float strike = StormStrike(motion); strike > 0.0f) {
                    co_yield PointLight{
                        .position = StormTarget(view, motion),
                        .color = Vector3Scale({0.45f, 0.85f, 1.0f}, (0.6f + 0.3f * strength) * strike * flicker),
                        .radius = 1.4f + 0.5f * strength,
                        .priority = true
                    };
                }
            } else if (const int forge = ForgeLevel(motion); forge > 0) {
                const auto strength = static_cast<float>(forge);
                const float beat = 0.88f + 0.12f * std::sin(view.elapsed * 2.6f + static_cast<float>(id));
                const float facing = motion.facing * DEG2RAD;
                co_yield PointLight{
                    .position = Vector3Add(position, {std::sin(facing) * 0.25f, motion.body->height * 0.35f, std::cos(facing) * 0.25f}),
                    .color = Vector3Scale({1.0f, 0.42f, 0.12f}, strength * (0.08f + 0.34f * night) * beat * presence),
                    .radius = 0.9f + 0.3f * strength
                };
                if (const float strike = ForgeStrike(motion); strike > 0.0f) {
                    co_yield PointLight{
                        .position = Vector3Add(ForgeTarget(view, motion), {0.0f, 0.1f, 0.0f}),
                        .color = Vector3Scale({1.0f, 0.58f, 0.22f}, (0.8f + 0.5f * strength) * strike),
                        .radius = 1.4f + 0.5f * strength,
                        .priority = true
                    };
                }
            } else if (const int lantern = LanternLevel(motion); lantern > 0) {
                const auto strength = static_cast<float>(lantern);
                const float beat = 0.88f + 0.12f * std::sin(view.elapsed * 2.1f + static_cast<float>(id));
                const float power = 0.35f + strength * (0.10f + 0.34f * night) + 1.2f * LanternCharge(motion);
                co_yield PointLight{
                    .position = Vector3Add(position, {0.0f, motion.body->height * 0.75f, 0.0f}),
                    .color = Vector3Scale({1.0f, 0.60f, 0.26f}, power * beat * presence),
                    .radius = 1.1f + 0.35f * strength
                };
                if (const float strike = LanternStrike(motion); strike > 0.0f) {
                    co_yield PointLight{
                        .position = LanternTarget(view, motion),
                        .color = Vector3Scale({1.0f, 0.55f, 0.42f}, (0.7f + 0.4f * strength) * strike),
                        .radius = 1.4f + 0.5f * strength,
                        .priority = true
                    };
                }
            } else if (motion.level >= 3) {
                co_yield PointLight{
                    .position = Vector3Add(position, {0.0f, 0.2f, 0.0f}),
                    .color = ColorVector(LevelColor(motion.level),
                                         (0.5f + 0.4f * static_cast<float>(motion.level - 3)) * (0.6f + 0.6f * night) * presence),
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
            const bool ownLight = FireLevel(motion) > 0 || StormLevel(motion) > 0 || ForgeLevel(motion) > 0 ||
                                  LanternLevel(motion) > 0;
            co_yield PointLight{
                .position = position,
                .color = Vector3Scale({
                    static_cast<float>(color.r) / 255.0f,
                    static_cast<float>(color.g) / 255.0f,
                    static_cast<float>(color.b) / 255.0f
                }, (ownLight ? 0.25f : 0.9f) * night * presence),
                .radius = 1.4f
            };
        }
    }
}
