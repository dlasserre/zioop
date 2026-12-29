#include "zioop/gui/render/effects/dragon_fire.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"

import std;


namespace gui::render {
    namespace {
        constexpr float BreathStart = 0.27f; // In seconds, inside the attack movement.
        constexpr float BreathEnd = 0.54f;
        constexpr float PuffLife = 0.26f;
        constexpr Vector3 Up{0.0f, 1.0f, 0.0f};

        // What changes from one level to the next, for a monster one unit tall.
        struct Fierceness {
            float crest;    // Length of the flames of the crest.
            float back;     // Length of the flames of the back.
            int embers;
            float halo;
            float reach;    // Length of the breath, in cells.
            float breath;   // Width of the breath.
            int puffs;
        };

        constexpr std::array<Fierceness, 4> levels{{
            {.crest = 0.0f, .back = 0.0f, .embers = 0, .halo = 0.0f, .reach = 0.20f, .breath = 0.10f, .puffs = 7},
            {.crest = 0.17f, .back = 0.0f, .embers = 4, .halo = 0.10f, .reach = 0.42f, .breath = 0.17f, .puffs = 16},
            {.crest = 0.27f, .back = 0.13f, .embers = 9, .halo = 0.18f, .reach = 0.62f, .breath = 0.25f, .puffs = 22},
            {.crest = 0.38f, .back = 0.22f, .embers = 16, .halo = 0.26f, .reach = 0.82f, .breath = 0.33f, .puffs = 30}
        }};

        float ramp(const float value, const float from, const float to) {
            const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        float attackTime(const scene::AgentMotion &motion) {
            const bool attacking = motion.animation >= 0 && motion.animation == motion.body->attackAnimation;
            return attacking ? static_cast<float>(motion.frame) / 60.0f + motion.animationTimer : -1.0f;
        }

        // The fire points of one monster, placed in the world for the pose of this picture.
        struct FirePoints {
            std::array<Vector3, assets::FireSockets::Crest> crest{};
            std::array<Vector3, assets::FireSockets::Back> back{};
            std::array<Vector3, 2> nose{};
            Vector3 mouth{};
            Vector3 center{};  // Middle of the crest.
            Vector3 forward{}; // Where the monster looks.
            Vector3 wind{};    // Pushes the flames backward while it runs.
            float height{};
        };

        FirePoints place(const assets::ModelRender &body, Vector3 position, const float facing, const float growth) {
            position.y += body.baseY * growth;
            const Matrix world = MatrixMultiply(body.model.transform,
                                                PlacementTransform(position, facing, body.scale * growth));
            const auto at = [&](const int bone) {
                const Vector3 rest = body.model.bindPose[bone].translation;
                return Vector3Transform(Vector3Transform(rest, body.model.meshes[0].boneMatrices[bone]), world);
            };

            FirePoints points{.height = body.height * growth};
            std::ranges::transform(body.fire.crest, points.crest.begin(), at);
            std::ranges::transform(body.fire.back, points.back.begin(), at);
            std::ranges::transform(body.fire.nose, points.nose.begin(), at);
            points.mouth = at(body.fire.mouth);
            // The two lowest points are on each side of the head.
            points.center = Vector3Lerp(points.crest[points.crest.size() - 2], points.crest.back(), 0.5f);
            points.forward = {std::sin(facing * DEG2RAD), 0.0f, std::cos(facing * DEG2RAD)};
            return points;
        }

        void drawBody(const FrameView &view, const FirePoints &points, const Fierceness &fierceness,
                      const float charge, const int seed) {
            const auto burn = [&](const Vector3 tip, const Vector3 outward, const float size, const int number) {
                const float phase = hash01(seed, number, 831) * 6.0f;
                const float beat = 0.85f + 0.15f * std::sin(view.elapsed * 7.0f + phase * 5.0f);
                const float length = points.height * size * beat * (1.0f + 0.45f * charge) * (0.85f + 0.05f * phase);
                Vector3 direction = Vector3Add(Vector3Scale(outward, 0.55f), Vector3Scale(Up, 0.75f));
                direction = Vector3Normalize(Vector3Add(direction, points.wind));
                const Vector3 foot = Vector3Subtract(tip, Vector3Scale(direction, length * 0.42f));
                DrawFlame(view, view.terrain.torchFire(), foot, Vector3Scale(direction, length * 1.35f), length * 1.05f,
                          seed * 64 + number, 1.0f);
            };
            const auto outward = [&](const Vector3 tip) {
                return Vector3Normalize(Vector3Subtract(tip, points.center));
            };

            int number = 0;
            for (const Vector3 &tip: points.crest) {
                burn(tip, outward(tip), fierceness.crest, number++);
            }
            // From the third level, the flames meet: the crest is a burning mane.
            if (fierceness.crest > 0.2f) {
                for (std::size_t i = 0; i + 1 < points.crest.size(); ++i) {
                    const Vector3 &next = points.crest[i == 0 ? 1 : std::min(i + 2, points.crest.size() - 1)];
                    const Vector3 middle = Vector3Lerp(Vector3Lerp(points.crest[i], next, 0.5f), points.center, 0.22f);
                    burn(middle, outward(middle), fierceness.crest * 0.8f, number++);
                }
            }
            if (fierceness.back > 0.0f) {
                for (const Vector3 &tip: points.back) {
                    burn(tip, Vector3Negate(points.forward), fierceness.back, number++);
                }
            }
        }

        // Every puff leaves the mouth at its own time: its place only depends on the time since then.
        void drawBreath(const FrameView &view, const FirePoints &points, const Fierceness &fierceness,
                        const float time, const int seed) {
            for (int k = 0; k < fierceness.puffs; ++k) {
                const float share = static_cast<float>(k) / static_cast<float>(fierceness.puffs);
                const float age = (time - BreathStart - share * (BreathEnd - BreathStart)) / PuffLife;
                if (age <= 0.0f || age >= 1.0f) {
                    continue;
                }
                const auto jitter = [&](const int number) { return hash01(seed + k, number, 837) - 0.5f; };
                const Vector3 direction = Vector3Normalize({
                    points.forward.x + 0.34f * jitter(0), -0.10f + 0.24f * jitter(1), points.forward.z + 0.34f * jitter(2)
                });
                const float way = fierceness.reach * (1.0f - (1.0f - age) * (1.0f - age));
                Vector3 middle = Vector3Add(points.mouth, Vector3Scale(direction, way));
                middle.y += 0.10f * age * age * fierceness.reach;
                const float width = fierceness.breath * (0.30f + 0.95f * std::sqrt(age));
                const float length = width * 1.5f;
                // At the start the puff is all in front of the mouth.
                const float behind = std::min(length * 0.5f, way + length * 0.12f);
                DrawFlame(view, view.terrain.campFire(), Vector3Subtract(middle, Vector3Scale(direction, behind)),
                          Vector3Scale(direction, length), width, seed + k * 7,
                          std::min(age * 9.0f, 1.0f) * std::pow(1.0f - age, 0.55f));
            }
        }

        void drawSmoke(const FrameView &view, const Vector3 from, const Vector3 push, const float size,
                       const float age, const float alpha) {
            if (age <= 0.0f || age >= 1.0f) {
                return;
            }
            Vector3 position = Vector3Add(from, Vector3Scale(push, 1.0f - (1.0f - age) * (1.0f - age)));
            position.y += size * 2.6f * age;
            DrawBillboard(view.camera, view.assets.glow(), position, size * (0.5f + 1.5f * age),
                          Fade(Color{128, 122, 120, 255}, alpha * (1.0f - age) * std::min(age * 6.0f, 1.0f)));
        }

        void drawEmbers(const FrameView &view, const FirePoints &points, const Fierceness &fierceness,
                        const float time, const float night, const int seed) {
            const auto glow = [&](const Vector3 position, const float size, const Color color, const float alpha) {
                DrawBillboard(view.camera, view.assets.glow(), position, size, Fade(color, std::min(alpha, 1.0f)));
            };
            const float beat = 0.85f + 0.15f * std::sin(view.elapsed * 8.0f + static_cast<float>(seed));
            if (fierceness.halo > 0.0f) {
                const Vector3 top = Vector3Lerp(points.center, points.crest[0], 0.6f);
                glow(top, points.height * 1.9f, {255, 110, 35, 255}, fierceness.halo * beat * (0.45f + 0.75f * night));
            }
            for (int k = 0; k < fierceness.embers; ++k) {
                const float offset = hash01(seed, k, 841);
                const float life = std::fmod(view.elapsed * (0.45f + 0.35f * offset) + offset * 7.0f, 1.0f);
                const float turn = view.elapsed * 2.4f + offset * 20.0f;
                Vector3 ember = points.crest[static_cast<std::size_t>(k) % points.crest.size()];
                ember.x += 0.035f * std::sin(turn) + points.wind.x * life * 0.3f;
                ember.y += life * points.height * 0.75f;
                ember.z += 0.035f * std::cos(turn * 0.8f) + points.wind.z * life * 0.3f;
                glow(ember, 0.022f * (1.2f - life * 0.6f), {255, 165, 60, 255}, 1.3f * (1.0f - life));
            }

            if (time < BreathStart) {
                return;
            }
            const float light = ramp(time, BreathStart, BreathStart + 0.05f) * (1.0f - ramp(time, BreathEnd, BreathEnd + 0.12f));
            glow(points.mouth, fierceness.breath * 2.2f, {255, 170, 70, 255}, 0.4f * light);
            glow(Vector3Add(points.mouth, Vector3Scale(points.forward, fierceness.reach * 0.55f)),
                 fierceness.reach * 1.3f, {255, 105, 30, 255}, light * (0.12f + 0.20f * night));
            // Sparks fly further than the flames, then fall.
            for (int k = 0; k < fierceness.puffs; ++k) {
                const float leave = BreathStart + hash01(seed, k, 853) * (BreathEnd - BreathStart);
                const float age = (time - leave) / 0.32f;
                if (age <= 0.0f || age >= 1.0f) {
                    continue;
                }
                const auto jitter = [&](const int number) { return hash01(seed + k, number, 857) - 0.5f; };
                Vector3 spark = Vector3Add(points.mouth, Vector3Scale(points.forward, fierceness.reach * 1.2f * age));
                spark.x += jitter(0) * 0.5f * age * fierceness.reach;
                spark.y += (0.35f * jitter(1) + 0.12f - 0.35f * age) * age * fierceness.reach;
                spark.z += jitter(2) * 0.5f * age * fierceness.reach;
                glow(spark, 0.024f, {255, 190, 90, 255}, 1.4f * (1.0f - age));
            }
        }
    }

    void DrawFlame(const FrameView &view, const Texture2D &film, const Vector3 foot, const Vector3 along,
                   const float width, const int seed, const float strength) {
        const Vector3 toEye = Vector3Subtract(view.camera.position, foot);
        const Vector3 side = Vector3Scale(Vector3Normalize(Vector3CrossProduct(along, toEye)), width * 0.5f);
        const Vector3 top = Vector3Add(foot, along);
        const bool mirrored = hash01(seed, 0, 829) < 0.5f;
        const float left = mirrored ? 1.0f : 0.0f;

        const auto corner = [](const Vector3 point, const float u, const float v) {
            rlTexCoord2f(u, v);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(film.id);
        rlBegin(RL_QUADS);
        rlColor4ub(static_cast<unsigned char>(hash01(seed, 1, 829) * 255.0f), 255,
                   static_cast<unsigned char>(std::clamp(strength, 0.0f, 1.0f) * 255.0f), 255);
        corner(Vector3Subtract(foot, side), left, 1.0f);
        corner(Vector3Add(foot, side), 1.0f - left, 1.0f);
        corner(Vector3Add(top, side), 1.0f - left, 0.0f);
        corner(Vector3Subtract(top, side), left, 0.0f);
        rlEnd();
        rlSetTexture(0);
    }

    int FireLevel(const scene::AgentMotion &motion) {
        if (!motion.body || motion.body->fire.mouth < 0) {
            return 0;
        }
        // The new level only shows once the new body is there.
        const int level = static_cast<int>(motion.level) - (motion.evolution ? 1 : 0);
        return std::clamp(level, 1, static_cast<int>(levels.size()));
    }

    float FireCharge(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return ramp(time, 0.04f, BreathStart) * (1.0f - ramp(time, BreathEnd - 0.05f, BreathEnd + 0.2f));
    }

    float FireBreath(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return ramp(time, BreathStart, BreathStart + 0.08f) * (1.0f - ramp(time, BreathEnd, BreathEnd + 0.16f));
    }

    void DrawDragonFire(const FrameView &view, const float night) {
        struct Burning {
            FirePoints points;
            Fierceness fierceness;
            float time; // Since the start of the attack, below 0 when there is none.
            float charge;
            int seed;
        };
        std::vector<Burning> monsters;
        // Strength: how much of its fire a monster has. It comes after the body, and dies before it.
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float strength) {
            if (FireLevel(motion) == 0 || strength <= 0.0f) {
                return;
            }
            // The pose is shared by all the monsters of the same kind: it is set again for each of them.
            view.creatures.setPose(*motion.body, FrameView::agentPose(motion));
            Fierceness fierceness = levels[static_cast<std::size_t>(FireLevel(motion) - 1)];
            fierceness.crest *= strength;
            fierceness.back *= strength;
            fierceness.halo *= strength;
            fierceness.embers = static_cast<int>(static_cast<float>(fierceness.embers) * strength);
            Burning monster{
                .points = place(*motion.body, feet, motion.facing, motion.growth),
                .fierceness = fierceness,
                .time = attackTime(motion),
                .charge = FireCharge(motion),
                .seed = static_cast<int>(id) * 101
            };
            if (motion.animation == motion.body->walkAnimation) {
                monster.points.wind = Vector3Scale(monster.points.forward, -0.55f);
            }
            monsters.push_back(monster);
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
        if (monsters.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &monster: monsters) {
            const auto &points = monster.points;
            // A breath out of the nose now and then, and what is left of a small fire after the attack.
            const float cycle = std::fmod(view.elapsed + static_cast<float>(monster.seed) * 0.37f, 3.1f);
            for (int k = 0; k < 4; ++k) {
                const float age = (cycle - 0.10f * static_cast<float>(k)) / 1.1f;
                const Vector3 push = Vector3Scale(points.forward, points.height * 0.22f);
                for (const Vector3 &nose: points.nose) {
                    drawSmoke(view, nose, push, points.height * 0.09f, age, 0.13f);
                }
                if (monster.time > BreathEnd - 0.12f) {
                    drawSmoke(view, points.mouth, Vector3Scale(points.forward, monster.fierceness.reach * 0.5f),
                              points.height * 0.20f, (monster.time - BreathEnd + 0.12f - 0.03f * static_cast<float>(k)) / 0.36f,
                              0.30f);
                }
            }
        }
        EndBlendMode();

        view.terrain.beginFlames(view.elapsed);
        for (const auto &monster: monsters) {
            if (monster.fierceness.crest > 0.0f) {
                drawBody(view, monster.points, monster.fierceness, monster.charge, monster.seed);
            }
            if (monster.time >= BreathStart) {
                drawBreath(view, monster.points, monster.fierceness, monster.time, monster.seed);
            }
        }
        view.terrain.endFlames();

        const AdditiveScope additive;
        for (const auto &monster: monsters) {
            drawEmbers(view, monster.points, monster.fierceness, monster.time, night, monster.seed);
        }
    }
}
