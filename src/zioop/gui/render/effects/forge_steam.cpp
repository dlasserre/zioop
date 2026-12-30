#include "zioop/gui/render/effects/forge_steam.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"

import std;


namespace gui::render {
    namespace {
        constexpr float StrikeStart = 0.27f; // In seconds, inside the attack movement.
        constexpr float StrikeEnd = 0.54f;
        constexpr float Gravity = 2.6f;      // In cells: the sparks are small, they fall slowly.
        constexpr Color Hot{255, 130, 40, 255};
        constexpr Color White{255, 225, 170, 255};

        // What changes from one level to the next. Sizes are for a golem one unit tall.
        struct Furnace {
            int puffs;    // Clouds above each chimney.
            float puff;   // Size of a cloud.
            float halo;   // Glow in front of the heart.
            int embers;   // They fly out of the chimneys.
            float reach;  // Length of the blow without a target, in cells.
            float blow;   // Size of the flash on the target, in cells.
            int sparks;
        };

        constexpr std::array<Furnace, 4> levels{{
            {.puffs = 4, .puff = 0.10f, .halo = 0.55f, .embers = 0, .reach = 0.40f, .blow = 0.16f, .sparks = 14},
            {.puffs = 5, .puff = 0.12f, .halo = 0.70f, .embers = 3, .reach = 0.50f, .blow = 0.22f, .sparks = 24},
            {.puffs = 6, .puff = 0.14f, .halo = 0.85f, .embers = 7, .reach = 0.62f, .blow = 0.29f, .sparks = 38},
            {.puffs = 7, .puff = 0.17f, .halo = 1.00f, .embers = 14, .reach = 0.75f, .blow = 0.37f, .sparks = 56}
        }};

        float ramp(const float value, const float from, const float to) {
            const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        float attackTime(const scene::AgentMotion &motion) {
            const bool attacking = motion.animation >= 0 && motion.animation == motion.body->attackAnimation;
            return attacking ? static_cast<float>(motion.frame) / 60.0f + motion.animationTimer : -1.0f;
        }

        struct Golem {
            std::array<Vector3, 2> steam{};
            Vector3 heart{};
            Vector3 fist{}; // The right one: it strikes.
            Vector3 mouth{};
            Vector3 forward{};
            Vector3 target{};
            float height{};
            float walk{};       // 1 while it walks: the steam stays behind.
            Furnace furnace{};
            float strength{1.0f}; // How much of its fire it has.
            float time{-1.0f};  // Since the start of the attack, below 0 when there is none.
            float charge{};
            float strike{};
            int seed{};
        };

        // Puts the forge points of a golem in the world, for the pose of this picture.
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

        // Every cloud leaves at its own time: its place only depends on the time since then.
        void drawSteam(const FrameView &view, const Golem &golem, const float night) {
            const auto &furnace = golem.furnace;
            const Vector3 drift = Vector3Scale(golem.forward, -0.9f * golem.walk);
            for (std::size_t side = 0; side < golem.steam.size(); ++side) {
                const Vector3 from = golem.steam[side];
                const int seed = golem.seed + 37 * static_cast<int>(side);
                for (int k = 0; k < furnace.puffs; ++k) {
                    const float clock = view.elapsed * 0.55f + static_cast<float>(k) / static_cast<float>(furnace.puffs) +
                                        0.5f * static_cast<float>(side);
                    const float life = clock - std::floor(clock);
                    const int turn = seed + k + static_cast<int>(clock) * 53;
                    const auto jitter = [&](const int number) { return hash01(turn, number, 1087) - 0.5f; };
                    Vector3 cloud = Vector3Add(from, Vector3Scale(drift, golem.height * life));
                    cloud.x += golem.height * 0.30f * jitter(0) * life;
                    cloud.y += golem.height * 0.75f * life * (1.4f - 0.4f * life);
                    cloud.z += golem.height * 0.30f * jitter(1) * life;
                    const float size = golem.height * furnace.puff * (1.0f + 2.2f * life) * (0.85f + 0.5f * jitter(2));
                    DrawSteam(view, cloud, size, golem.strength * 0.45f * std::min(life * 8.0f, 1.0f) * (1.0f - life), night);
                }
                // The blow empties the boiler: a jet that shoots up, then opens.
                for (int k = 0; golem.time >= 0.0f && k < 6 + 2 * furnace.puffs; ++k) {
                    const float life = (golem.time - StrikeStart + 0.05f - 0.014f * static_cast<float>(k)) / 0.40f;
                    if (life <= 0.0f || life >= 1.0f) {
                        continue;
                    }
                    const auto jitter = [&](const int number) { return hash01(seed + k, number, 1091) - 0.5f; };
                    const float way = golem.height * 1.1f * (1.0f - (1.0f - life) * (1.0f - life));
                    const Vector3 cloud{from.x + way * 0.5f * jitter(0), from.y + way * (0.8f + 0.4f * jitter(1)),
                                        from.z + way * 0.5f * jitter(2)};
                    DrawSteam(view, cloud, golem.height * furnace.puff * (0.8f + 2.6f * life), 0.60f * (1.0f - life), night);
                }
            }
        }

        // The dust and the steam that the blow pushes away on the ground.
        void drawShock(const FrameView &view, const Golem &golem, const float night) {
            const float life = (golem.time - StrikeStart) / 0.45f;
            if (life <= 0.0f || life >= 1.0f) {
                return;
            }
            const float open = 1.0f - (1.0f - life) * (1.0f - life);
            const int clouds = 8 + golem.furnace.sparks / 5;
            for (int k = 0; k < clouds; ++k) {
                const float angle = (static_cast<float>(k) + hash01(golem.seed, k, 1093)) * 2.0f * PI / static_cast<float>(clouds);
                const float far = golem.furnace.blow * (0.4f + 1.3f * open);
                Vector3 cloud{golem.target.x + std::cos(angle) * far, 0.0f, golem.target.z + std::sin(angle) * far};
                cloud.y = view.terrain.heightAt(cloud.x, cloud.z) + golem.furnace.blow * (0.15f + 0.35f * life);
                DrawSteam(view, cloud, golem.furnace.blow * (0.5f + 0.9f * open), 0.42f * (1.0f - life), night);
            }
        }

        void drawFire(const FrameView &view, const Golem &golem, const float night, const bool light) {
            const auto &furnace = golem.furnace;
            const auto glow = [&](const Vector3 position, const float size, const Color color, const float strength) {
                if (light) {
                    DrawBillboard(view.camera, view.assets.glow(), position, size, Fade(color, std::clamp(strength, 0.0f, 1.0f)));
                }
            };
            const float beat = 0.85f + 0.15f * std::sin(view.elapsed * 2.6f + static_cast<float>(golem.seed));
            const float shine = golem.strength * (0.16f + 0.30f * night);
            glow(golem.heart, golem.height * furnace.halo * (1.0f + 0.5f * golem.charge), Hot, shine * beat + 0.3f * golem.charge);
            glow(golem.mouth, golem.height * 0.45f, Hot, 0.5f * golem.charge);
            glow(golem.fist, golem.height * 0.55f, Hot, 0.9f * golem.charge);
            glow(golem.fist, golem.height * 0.22f, White, golem.charge);

            for (int k = 0; k < furnace.embers; ++k) {
                const float clock = view.elapsed * (0.45f + 0.35f * hash01(golem.seed, k, 1097)) + hash01(golem.seed, k, 1103) * 7.0f;
                const float life = clock - std::floor(clock);
                const float turn = view.elapsed * 2.2f + static_cast<float>(k) * 2.4f;
                Vector3 ember = golem.steam[static_cast<std::size_t>(k) % golem.steam.size()];
                ember.x += 0.05f * std::sin(turn) * life - golem.forward.x * golem.walk * golem.height * 0.6f * life;
                ember.y += golem.height * 0.7f * life;
                ember.z += 0.05f * std::cos(turn * 0.8f) * life - golem.forward.z * golem.walk * golem.height * 0.6f * life;
                glow(ember, 0.024f * (1.2f - 0.6f * life), {255, 165, 60, 255}, 1.3f * golem.strength * (1.0f - life));
            }

            const float since = golem.time - StrikeStart;
            if (since <= 0.0f) {
                return;
            }
            // Hot metal flies from the fist to the target, then bounces everywhere.
            const Vector3 way = Vector3Subtract(golem.target, golem.fist);
            for (int k = 0; k < furnace.sparks; ++k) {
                const auto jitter = [&](const int number) { return hash01(golem.seed + k, number, 1109) - 0.5f; };
                if (k % 3 == 0) {
                    const float life = (since - 0.10f * hash01(golem.seed, k, 1117)) / 0.09f;
                    if (life > 0.0f && life < 1.0f) {
                        const float wide = furnace.blow * 0.8f;
                        const Vector3 end = Vector3Add(way, {jitter(0) * wide, jitter(1) * wide, jitter(2) * wide});
                        DrawHotSpark(view, Vector3Add(golem.fist, Vector3Scale(end, life)), Vector3Scale(end, 9.0f), 0.030f, 1.0f, light);
                    }
                }
                const float age = since - 0.03f - 0.10f * hash01(golem.seed, k, 1123);
                const float life = age / (0.28f + 0.22f * hash01(golem.seed, k, 1129));
                if (life > 0.0f && life < 1.0f) {
                    const float angle = hash01(golem.seed, k, 1151) * 2.0f * PI;
                    const float push = furnace.blow * (2.2f + 3.4f * hash01(golem.seed, k, 1153));
                    const Vector3 start{std::cos(angle) * push, (0.35f + 0.9f * hash01(golem.seed, k, 1163)) * push, std::sin(angle) * push};
                    const Vector3 speed{start.x, start.y - 2.0f * Gravity * age, start.z};
                    Vector3 spark = Vector3Add(golem.target, Vector3Scale(start, age));
                    spark.y = std::max(spark.y - Gravity * age * age, view.terrain.heightAt(spark.x, spark.z) + 0.01f);
                    DrawHotSpark(view, spark, speed, 0.026f * (1.2f - 0.7f * life), 1.3f * (1.0f - life * life), light);
                }
            }
            const float flash = golem.strike * (1.0f - ramp(since, 0.03f, 0.20f));
            const Vector3 middle = Vector3Add(golem.target, {0.0f, 0.4f * furnace.blow, 0.0f}); // Not cut by the ground.
            glow(middle, furnace.blow * 2.2f, Hot, (0.45f + 0.25f * night) * golem.strike);
            glow(middle, furnace.blow * 1.5f, White, flash);
        }
    }

    void DrawSteam(const FrameView &view, const Vector3 position, const float size, const float strength, const float night) {
        // The glow already fades to black on its side: the colour must fade the same way.
        const Vector3 color = Vector3Scale(Vector3Lerp({0.95f, 0.96f, 0.98f}, {0.36f, 0.40f, 0.48f}, night), strength);
        DrawBillboard(view.camera, view.assets.glow(), position, size, ColorFromNormalized({color.x, color.y, color.z, strength}));
    }

    void DrawHotSpark(const FrameView &view, const Vector3 position, const Vector3 speed, const float width,
                      const float strength, const bool light) {
        const float shine = std::clamp(strength, 0.0f, 1.0f);
        const Vector3 half = Vector3Scale(speed, 0.020f);
        const Vector3 side = Vector3Normalize(Vector3CrossProduct(half, Vector3Subtract(view.camera.position, position)));
        // The round glow, stretched along the way: thin at both ends.
        const auto streak = [&](const float size, const Color color) {
            const Vector3 across = Vector3Scale(side, width * size);
            const auto corner = [&](const float u, const float v) {
                const Vector3 point = Vector3Add(position, Vector3Add(Vector3Scale(half, u), Vector3Scale(across, v)));
                rlTexCoord2f(0.5f + 0.5f * u, 0.5f + 0.5f * v);
                rlVertex3f(point.x, point.y, point.z);
            };
            rlColor4ub(color.r, color.g, color.b, color.a);
            corner(-1.0f, -1.0f);
            corner(-1.0f, 1.0f);
            corner(1.0f, 1.0f);
            corner(1.0f, -1.0f);
        };
        rlSetTexture(view.assets.glow().id);
        rlBegin(RL_QUADS);
        if (light) {
            streak(1.0f, Fade(Hot, shine));
            streak(0.5f, Fade(White, shine));
        } else {
            streak(1.1f, Fade(Color{235, 85, 10, 255}, shine));
        }
        rlEnd();
        rlSetTexture(0);
    }

    int ForgeLevel(const scene::AgentMotion &motion) {
        if (!motion.body || motion.body->forge.mouth < 0) {
            return 0;
        }
        // The new level only shows once the new body is there.
        const int level = static_cast<int>(motion.level) - (motion.evolution ? 1 : 0);
        return std::clamp(level, 1, static_cast<int>(levels.size()));
    }

    float ForgeCharge(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return ramp(time, 0.02f, StrikeStart - 0.05f) * (1.0f - ramp(time, StrikeEnd - 0.05f, StrikeEnd + 0.18f));
    }

    float ForgeStrike(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return ramp(time, StrikeStart - 0.01f, StrikeStart + 0.02f) * (1.0f - ramp(time, StrikeStart + 0.08f, StrikeEnd));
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
        // Strength: how much of its fire a golem has. It comes after the body, and dies before it.
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float strength) {
            if (ForgeLevel(motion) == 0 || strength <= 0.0f) {
                return;
            }
            // The pose is shared by all the monsters of the same kind: it is set again for each of them.
            view.creatures.setPose(*motion.body, FrameView::agentPose(motion));
            Golem golem{
                .target = ForgeTarget(view, motion),
                .walk = motion.animation == motion.body->walkAnimation ? 1.0f : 0.0f,
                .furnace = levels[static_cast<std::size_t>(ForgeLevel(motion) - 1)],
                .strength = strength,
                .time = attackTime(motion),
                .charge = ForgeCharge(motion),
                .strike = ForgeStrike(motion),
                .seed = static_cast<int>(id) * 101
            };
            place(golem, motion, feet);
            golems.push_back(golem);
        };
        for (const auto &[id, agent]: view.snapshot.agents) {
            if (const auto it = view.scene.motions().find(id); it != view.scene.motions().end()) {
                add(id, it->second, view.agentFeet(id, agent), ramp(scene::Presence(it->second), 0.75f, 1.0f));
            }
        }
        for (const auto &corpse: view.scene.corpses()) {
            add(corpse.id, corpse.motion, view.corpseFeet(corpse),
                corpse.peaceful ? ramp(scene::Presence(corpse), 0.4f, 1.0f) : 1.0f - ramp(corpse.age, 0.0f, 0.6f));
        }
        if (golems.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const auto &golem: golems) {
            drawSteam(view, golem, night);
            drawShock(view, golem, night);
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &golem: golems) {
            drawFire(view, golem, night, false);
        }
        EndBlendMode();
        const AdditiveScope additive;
        for (const auto &golem: golems) {
            drawFire(view, golem, night, true);
        }
    }
}
