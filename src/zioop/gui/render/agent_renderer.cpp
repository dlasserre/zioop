#include "zioop/gui/render/agent_renderer.hpp"

#include <raymath.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"

import std;


namespace gui::render {
    // The fire inside a monster beats slowly, and grows before it is spat out. The lightning trembles.
    static float EmberStrength(const scene::AgentMotion &motion, const float time) {
        if (const int lantern = LanternLevel(motion); lantern > 0) {
            const float beat = 0.88f + 0.12f * std::sin(time * 2.1f);
            return (0.35f + 0.12f * static_cast<float>(lantern)) * beat + 1.6f * LanternCharge(motion);
        }
        if (const int forge = ForgeLevel(motion); forge > 0) {
            const float beat = 0.85f + 0.15f * std::sin(time * 2.6f);
            return (0.4f + 0.3f * static_cast<float>(forge)) * beat + 2.0f * ForgeCharge(motion);
        }
        if (const int storm = StormLevel(motion); storm > 0) {
            const float beat = 0.8f + 0.2f * std::sin(time * 3.4f) * std::sin(time * 23.0f);
            return (0.25f + 0.22f * static_cast<float>(storm)) * beat + 1.6f * StormCharge(motion);
        }
        const int level = FireLevel(motion);
        if (level == 0) {
            return 0.0f;
        }
        const float beat = 0.8f + 0.2f * std::sin(time * 2.6f);
        return 0.55f * static_cast<float>(level - 1) * beat + (0.8f + 0.25f * static_cast<float>(level)) * FireCharge(motion);
    }

    // Fire burns the skin away, lightning and iron break into shards.
    static Melt BodyMelt(const scene::AgentMotion &motion, const float presence, const bool gentle) {
        const bool storm = StormLevel(motion) > 0;
        const bool forge = ForgeLevel(motion) > 0;
        const bool lantern = LanternLevel(motion) > 0;
        return {
            .presence = presence,
            .rise = gentle ? 0.55f : 0.35f,
            .shards = (storm || forge) && !gentle,
            .edge = storm     ? Vector3{0.10f, 0.85f, 0.80f}
                    : forge   ? Vector3{1.0f, 0.42f, 0.08f}
                    : lantern ? Vector3{1.0f, 0.38f, 0.32f}
                              : Vector3{1.0f, 0.30f, 0.05f}
        };
    }

    static void DrawTeamRing(const Vector3 feet, const Color color, const float size) {
        if (size <= 0.01f) {
            return;
        }
        const Vector3 ring{feet.x, feet.y + 0.004f, feet.z};
        DrawCylinder(ring, 0.19f * size, 0.19f * size, 0.008f, 24, color);
        DrawCylinderWires(ring, 0.21f * size, 0.21f * size, 0.009f, 24, ColorBrightness(color, 0.4f));
    }

    static Vector3 BodyGlow(const scene::AgentMotion &motion, const std::size_t id, const float time) {
        Vector3 glow{};
        if (const float intensity = LevelIntensity(motion.level); intensity > 0.0f) {
            const float pulse = 0.85f + 0.15f * std::sin(time * 3.0f + static_cast<float>(id));
            const Color aura = FireLevel(motion) > 0    ? Color{255, 105, 35, 255}
                               : StormLevel(motion) > 0 ? Color{25, 225, 175, 255}
                               : ForgeLevel(motion) > 0 ? Color{255, 140, 45, 255}
                               : LanternLevel(motion) > 0 ? Color{255, 45, 0, 255}
                                                        : LevelColor(motion.level);
            glow = ColorVector(aura, intensity * pulse * (LanternLevel(motion) > 0 ? 0.35f : 1.0f));
        }
        if (motion.evolutionLight > 0.0f) {
            const float light = motion.evolutionLight * motion.evolutionLight * 5.0f;
            glow = {glow.x + light, glow.y + 0.85f * light, glow.z + 0.5f * light};
        }
        // A short flash where the blow lands, with the color of the weapon.
        if (!motion.wounds.empty()) {
            const scene::Wound &last = motion.wounds.back();
            const Vector3 color = last.weapon == scene::Weapon::Lightning ? Vector3{0.3f, 1.0f, 1.2f}
                                  : last.weapon == scene::Weapon::Claws   ? Vector3{1.0f, 0.55f, 0.45f}
                                  : last.weapon == scene::Weapon::Glow    ? Vector3{1.2f, 0.55f, 0.65f}
                                                                          : Vector3{1.2f, 0.6f, 0.2f};
            glow = Vector3Add(glow, Vector3Scale(color, 2.6f * std::exp(-last.age / 0.07f)));
        }
        return glow;
    }

    // The usual aliens come and go in a beam: a thin bright line that takes the shape of the body.
    static void DrawBeamedBody(const FrameView &view, const scene::AgentMotion &motion, const Vector3 feet,
                               const Vector3 aura, const Vector3 beam, const float presence, const Color tint) {
        if (presence <= 0.0f) {
            return;
        }
        const auto &model = *motion.body;
        const float rest = 1.0f - presence;
        const float wide = 1.0f - 0.92f * rest * rest;
        const Matrix stretched = MatrixMultiply(MatrixScale(wide, 1.0f + 1.6f * rest * rest, wide),
                                                PlacementTransform({feet.x, feet.y + model.baseY * motion.growth, feet.z},
                                                                   motion.facing, model.scale * motion.growth));
        if (motion.animation >= 0) {
            UpdateModelAnimation(model.model, model.animations[motion.animation], motion.frame);
        }
        const bool colorPass = view.lighting.pass() == Lighting::Pass::Color;
        if (colorPass) {
            view.lighting.setGlow(Vector3Add(aura, Vector3Scale(beam, 9.0f * rest)));
        }
        view.lighting.drawModel(model.model, stretched, tint);
        if (colorPass) {
            view.lighting.setGlow({0.0f, 0.0f, 0.0f});
        }
    }

    static Matrix BodyTransform(const scene::AgentMotion &motion, const Vector3 feet) {
        const auto &model = *motion.body;
        return PlacementTransform({feet.x, feet.y + model.baseY * motion.growth, feet.z}, motion.facing, model.scale * motion.growth);
    }

    void DrawAgents(const FrameView &view) {
        const bool colorPass = view.lighting.pass() == Lighting::Pass::Color;

        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto it = view.scene.motions().find(id);
            if (it == view.scene.motions().end()) {
                continue;
            }
            const scene::AgentMotion &motion = it->second;
            const float presence = scene::Presence(motion);
            const Vector3 feet = view.agentFeet(id, agent);
            const Color color = TeamColor(agent.teamId);
            if (colorPass) {
                DrawTeamRing(feet, color, presence);
            }

            const auto &model = *motion.body;
            if (!model.modelReady) {
                if (colorPass) {
                    const Vector3 middle{feet.x, feet.y + 0.2f, feet.z};
                    DrawCube(middle, 0.25f, 0.4f, 0.25f, color);
                    if (view.selected == id) DrawCubeWires(middle, 0.26f, 0.41f, 0.26f, GOLD);
                }
                continue;
            }

            const Matrix transform = BodyTransform(motion, feet);
            const bool outlined = colorPass && view.selected == id && presence >= 1.0f;
            const Vector3 glow = BodyGlow(motion, id, view.elapsed);

            if (model.detailed) {
                view.creatures.setPose(model, FrameView::agentPose(motion));
                const float ember = EmberStrength(motion, view.elapsed + static_cast<float>(id));
                view.creatures.draw(view.lighting, model, transform, glow, ember, BodyMelt(motion, presence, false),
                                    motion.wounds);
                if (outlined) {
                    view.creatures.drawOutline(model.model, transform);
                }
            } else {
                DrawBeamedBody(view, motion, feet, glow, ColorVector(color, 1.0f), presence, WHITE);
                if (outlined) {
                    view.lighting.drawOutline(model.model, transform);
                }
            }
        }

        for (const auto &corpse: view.scene.corpses()) {
            const scene::AgentMotion &motion = corpse.motion;
            const auto &model = *motion.body;
            const float presence = scene::Presence(corpse);
            if (!model.modelReady || presence <= 0.0f) {
                continue;
            }
            const Vector3 feet = view.corpseFeet(corpse);
            const Color color = TeamColor(corpse.teamId);
            // The life of the monster goes out while it vanishes.
            const float life = corpse.peaceful ? presence : std::clamp(1.0f - corpse.age / 0.6f, 0.0f, 1.0f);
            if (colorPass) {
                DrawTeamRing(feet, color, life);
            }
            const Vector3 glow = Vector3Scale(BodyGlow(motion, corpse.id, view.elapsed), life);

            if (model.detailed) {
                const Matrix transform = BodyTransform(motion, feet);
                view.creatures.setPose(model, FrameView::agentPose(motion));
                const float ember = life * EmberStrength(motion, view.elapsed + static_cast<float>(corpse.id));
                view.creatures.draw(view.lighting, model, transform, glow, ember, BodyMelt(motion, presence, corpse.peaceful),
                                    motion.wounds);
            } else {
                DrawBeamedBody(view, motion, feet, glow, ColorVector(color, 1.0f), presence, ColorLerp(GRAY, WHITE, life));
            }
        }
    }

    void DrawBells(const FrameView &view) {
        struct Bell {
            const scene::AgentMotion *motion{};
            Vector3 feet{};
            Vector3 glow{};
            float ember{};
            Melt melt{};
        };
        std::vector<Bell> bells;
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float presence,
                             const float life, const bool gentle) {
            if (LanternLevel(motion) > 0) {
                bells.push_back({
                    .motion = &motion,
                    .feet = feet,
                    .glow = Vector3Scale(BodyGlow(motion, id, view.elapsed), life),
                    .ember = life * EmberStrength(motion, view.elapsed + static_cast<float>(id)),
                    .melt = BodyMelt(motion, presence, gentle)
                });
            }
        };
        for (const auto &[id, agent]: view.snapshot.agents) {
            if (const auto it = view.scene.motions().find(id); it != view.scene.motions().end()) {
                add(id, it->second, view.agentFeet(id, agent), scene::Presence(it->second), 1.0f, false);
            }
        }
        for (const auto &corpse: view.scene.corpses()) {
            const float presence = scene::Presence(corpse);
            const float life = corpse.peaceful ? presence : std::clamp(1.0f - corpse.age / 0.6f, 0.0f, 1.0f);
            add(corpse.id, corpse.motion, view.corpseFeet(corpse), presence, life, corpse.peaceful);
        }
        // From far to near: a bell shows through another one.
        std::ranges::sort(bells, std::ranges::greater{}, [&](const Bell &bell) {
            return Vector3DistanceSqr(view.camera.position, bell.feet);
        });
        for (const Bell &bell: bells) {
            // The pose is shared by all the monsters of the same kind: it is set again for each of them.
            view.creatures.setPose(*bell.motion->body, FrameView::agentPose(*bell.motion));
            view.creatures.drawGlass(view.lighting, *bell.motion->body, BodyTransform(*bell.motion, bell.feet), bell.glow, bell.ember, bell.melt);
        }
    }
}
