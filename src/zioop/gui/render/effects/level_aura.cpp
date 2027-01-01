#include "zioop/gui/render/effects/level_aura.hpp"

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"

import std;


namespace gui::render {
    void DrawLevelAuras(const FrameView &view) {
        const bool active = std::ranges::any_of(view.snapshot.agents | std::views::values, [](const auto &agent) {
            return agent.level >= 2;
        });
        if (!active) {
            return;
        }

        constexpr Vector3 axis{1.0f, 0.0f, 0.0f};

        const AdditiveScope additive;

        for (const auto &[id, agent]: view.snapshot.agents) {
            if (agent.level < 2) {
                continue;
            }
            const auto motion = view.scene.motions().find(id);
            if (motion == view.scene.motions().end() || scene::Presence(motion->second) < 1.0f) {
                continue;
            }

            const auto tier = static_cast<float>(agent.level - 1);
            // Fire, lightning, steam and lanterns already show the level: only the waves on the ground are left.
            const bool burning = FireLevel(motion->second) > 0;
            const bool stormy = StormLevel(motion->second) > 0;
            const bool forging = ForgeLevel(motion->second) > 0;
            const bool shining = LanternLevel(motion->second) > 0;
            const bool ownEffects = burning || stormy || forging || shining;
            const Color color = burning  ? Color{255, 120, 40, 255}
                                : stormy ? Color{50, 200, 255, 255}
                                : forging ? Color{255, 165, 70, 255}
                                : shining ? LanternPink
                                         : LevelColor(agent.level);
            const float seed = static_cast<float>(id);
            const float pulse = 0.8f + 0.2f * std::sin(view.elapsed * 3.0f + seed);
            const float height = view.agentBody(id, agent).height;
            const Vector3 base{
                motion->second.current.x,
                view.terrain.heightAt(motion->second.current.x, motion->second.current.z) + 0.01f,
                motion->second.current.z
            };
            const Vector3 body{base.x, base.y + height * 0.5f, base.z};

            if (!ownEffects) {
                DrawBillboard(view.camera, view.assets.glow(), body, (0.55f + 0.15f * tier) * pulse,
                              Fade(color, std::min(0.12f + 0.06f * tier, 0.4f)));
            }

            for (int ring = 0; ring < static_cast<int>(tier) && ring < 3; ++ring) {
                const float wave = std::fmod(view.elapsed * 0.5f + static_cast<float>(ring) / 3.0f + seed * 0.13f, 1.0f);
                DrawCircle3D(base, 0.18f + wave * 0.25f, axis, 90.0f, Fade(color, (1.0f - wave) * 0.7f));
            }

            if (ownEffects) {
                continue;
            }

            if (agent.level >= 3) {
                const int sparkles = 3 * static_cast<int>(agent.level - 2) + 3;
                for (int k = 0; k < sparkles; ++k) {
                    const float phase = static_cast<float>(k) / static_cast<float>(sparkles);
                    const float angle = view.elapsed * (1.2f + 0.2f * tier) + phase * 2.0f * PI;
                    const Vector3 sparkle{
                        body.x + std::cos(angle) * 0.28f,
                        body.y + std::sin(view.elapsed * 2.0f + phase * 6.0f) * height * 0.35f,
                        body.z + std::sin(angle) * 0.28f
                    };
                    DrawBillboard(view.camera, view.assets.glow(), sparkle, 0.07f, Fade(color, 0.9f));
                }

                const Vector3 crown{base.x, base.y + height + 0.03f + 0.015f * std::sin(view.elapsed * 2.0f + seed), base.z};
                for (int line = 0; line < 3; ++line) {
                    DrawCircle3D(crown, 0.09f + 0.004f * static_cast<float>(line), axis, 90.0f, Fade(color, 0.85f * pulse));
                }
                DrawBillboard(view.camera, view.assets.glow(), crown, 0.22f * pulse, Fade(color, 0.45f));
            }

            if (agent.level >= 4) {
                DrawCylinder(base, 0.14f, 0.02f, 1.3f, 16, Fade(color, 0.07f * pulse));
                for (int k = 0; k < 8; ++k) {
                    const float offset = hash01(static_cast<int>(id), k, 977);
                    const float life = std::fmod(view.elapsed * 0.35f + offset, 1.0f);
                    const Vector3 mote{
                        base.x + std::cos(offset * 40.0f) * 0.12f,
                        base.y + life * 1.3f,
                        base.z + std::sin(offset * 40.0f) * 0.12f
                    };
                    DrawBillboard(view.camera, view.assets.glow(), mote, 0.06f, Fade(color, (1.0f - life) * 0.8f));
                }
            }
        }
    }
}
