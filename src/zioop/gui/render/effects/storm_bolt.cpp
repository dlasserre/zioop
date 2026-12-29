#include "zioop/gui/render/effects/storm_bolt.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/lightning.hpp"

import std;


namespace gui::render {
    namespace {
        constexpr float StrikeStart = 0.27f; // In seconds, inside the attack movement.
        constexpr float StrikeEnd = 0.54f;

        // What changes from one level to the next.
        struct Voltage {
            float halo;   // Glow around each bulb, for a monster one unit tall.
            float arcs;   // Share of the time with an arc between the bulbs.
            int crystals; // Arcs that run on the back.
            int sparks;
            float reach;  // Length of the strike without a target, in cells.
            float width;  // Width of the strike, in cells.
            int branches;
        };

        constexpr std::array<Voltage, 4> levels{{
            {.halo = 0.30f, .arcs = 0.10f, .crystals = 0, .sparks = 2, .reach = 0.55f, .width = 0.016f, .branches = 1},
            {.halo = 0.36f, .arcs = 0.35f, .crystals = 0, .sparks = 5, .reach = 0.70f, .width = 0.021f, .branches = 3},
            {.halo = 0.42f, .arcs = 0.60f, .crystals = 2, .sparks = 9, .reach = 0.85f, .width = 0.027f, .branches = 5},
            {.halo = 0.48f, .arcs = 0.85f, .crystals = 4, .sparks = 15, .reach = 1.00f, .width = 0.034f, .branches = 7}
        }};

        float ramp(const float value, const float from, const float to) {
            const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        float attackTime(const scene::AgentMotion &motion) {
            const bool attacking = motion.animation >= 0 && motion.animation == motion.body->attackAnimation;
            return attacking ? static_cast<float>(motion.frame) / 60.0f + motion.animationTimer : -1.0f;
        }

        // The bolt points of one monster, placed in the world for the pose of this picture.
        struct BoltPoints {
            std::array<Vector3, assets::BoltSockets::Back> back{};
            std::array<Vector3, 2> antenna{};
            Vector3 tail{};
            Vector3 mouth{};
            float height{};
        };

        BoltPoints place(const assets::ModelRender &body, Vector3 position, const float facing, const float growth) {
            position.y += body.baseY * growth;
            const Matrix world = MatrixMultiply(body.model.transform,
                                                PlacementTransform(position, facing, body.scale * growth));
            const auto at = [&](const int bone) {
                const Vector3 rest = body.model.bindPose[bone].translation;
                return Vector3Transform(Vector3Transform(rest, body.model.meshes[0].boneMatrices[bone]), world);
            };

            BoltPoints points{.tail = at(body.bolt.tail), .mouth = at(body.bolt.mouth), .height = body.height * growth};
            std::ranges::transform(body.bolt.back, points.back.begin(), at);
            std::ranges::transform(body.bolt.antenna, points.antenna.begin(), at);
            return points;
        }

        struct Charged {
            BoltPoints points;
            Voltage voltage;
            Vector3 target{};
            float time{-1.0f}; // Since the start of the attack, below 0 when there is none.
            float charge{};
            float strike{};
            int seed{};
        };

        // Bulbs, sparks and small arcs of a monster that stands or walks.
        void drawBody(const FrameView &view, const Lightning &lightning, const Charged &monster, const float night) {
            const auto &[points, voltage, target, time, charge, strike, seed] = monster;
            const float height = points.height;
            const int beat = static_cast<int>(view.elapsed * 6.0f) + seed;
            const float pulse = 0.85f + 0.15f * std::sin(view.elapsed * 5.0f + static_cast<float>(seed));
            const float width = height * 0.045f * (1.0f + 0.8f * charge);
            const float halo = voltage.halo * height * (1.0f + 0.9f * charge) * pulse;
            const float shine = (0.30f + 0.35f * night) * (1.0f + charge);
            for (const Vector3 &bulb: points.antenna) {
                lightning.glow(bulb, halo, Lightning::Cold, shine);
            }
            lightning.glow(points.tail, halo * 0.7f, Lightning::Cold, shine * 0.8f);

            if (hash01(beat, 0, 919) < voltage.arcs + charge) {
                lightning.arc(points.antenna[0], points.antenna[1], width, 0.42f, seed, 0.75f + 0.25f * charge);
            }
            for (int k = 0; k < voltage.crystals; ++k) {
                if (hash01(beat, k, 929) < 0.45f + charge) {
                    // Along the back, then from the last crystal to the tail.
                    const auto next = static_cast<std::size_t>(k) + 1;
                    const Vector3 end = next < points.back.size() ? points.back[next] : points.tail;
                    lightning.arc(points.back[next - 1], end, width * 0.8f, 0.5f, seed + 31 * k, 0.8f);
                }
            }
            for (int k = 0; k < voltage.sparks; ++k) {
                const float offset = hash01(seed, k, 937);
                const float clock = view.elapsed * (0.9f + 0.6f * offset) + offset * 9.0f;
                const float life = clock - std::floor(clock);
                const int turn = seed + k + static_cast<int>(clock) * 53;
                const auto jitter = [&](const int number) { return hash01(turn, number, 941) - 0.5f; };
                Vector3 spark = k % 3 == 2 ? points.back[static_cast<std::size_t>(k / 3) % points.back.size()]
                                           : points.antenna[static_cast<std::size_t>(k % 3)];
                spark.x += jitter(0) * height * 0.7f * life;
                spark.y += (jitter(1) * 0.7f + 0.25f - 0.6f * life) * height * life;
                spark.z += jitter(2) * height * 0.7f * life;
                lightning.glow(spark, 0.030f * (1.2f - life), Lightning::Core, 1.2f * (1.0f - life));
            }
        }

        // The strike: both antennae meet in front of the mouth, then the bolt runs to the target.
        void drawStrike(const Lightning &lightning, const Charged &monster, const float night) {
            const auto &[points, voltage, target, time, charge, strike, seed] = monster;
            const Vector3 way = Vector3Subtract(target, points.mouth);
            const Vector3 meeting = Vector3Add(points.mouth, Vector3Scale(way, 0.12f));
            const float width = voltage.width;
            const float run = ramp(time, StrikeStart, StrikeStart + 0.05f); // The bolt needs an instant to get there.
            const Vector3 head = Vector3Lerp(meeting, target, run);
            // It strikes three times: bright, then weaker, then bright again.
            const float flash = strike * (0.72f + 0.28f * std::cos((time - StrikeStart) * 2.0f * PI / 0.09f));

            for (int k = 0; k < 2; ++k) {
                lightning.arc(points.antenna[static_cast<std::size_t>(k)], meeting, width * 0.8f, 0.22f, seed + 211 * k, 0.8f * strike);
            }
            lightning.glow(meeting, width * 6.0f, Lightning::Cold, 0.6f * flash);
            lightning.arc(meeting, head, width * 1.6f, 0.16f, seed + 401, flash);
            lightning.arc(meeting, head, width * 0.8f, 0.34f, seed + 457, strike);
            for (int k = 0; k < voltage.branches; ++k) {
                const float part = (static_cast<float>(k) + 0.5f) / static_cast<float>(voltage.branches);
                const auto jitter = [&](const int number) { return hash01(seed + k + static_cast<int>(time * 24.0f), number, 947) - 0.5f; };
                const Vector3 foot = Vector3Lerp(meeting, head, part * 0.9f);
                const float length = Vector3Length(way) * 0.55f;
                const Vector3 end = Vector3Add(Vector3Add(foot, Vector3Scale(way, 0.22f)),
                                               {jitter(0) * length, jitter(1) * length, jitter(2) * length});
                lightning.arc(foot, end, width * 0.5f, 0.35f, seed + 503 * (k + 1), 0.6f * strike);
            }

            // The blow: a flash, short arcs that hold the target, and sparks thrown all around.
            const float blow = run * strike;
            lightning.glow(target, width * 13.0f, Lightning::Cold, (0.35f + 0.25f * night) * blow);
            lightning.glow(target, width * 5.0f, Lightning::Core, 0.8f * flash * run);
            for (int k = 0; k < 3 + voltage.branches; ++k) {
                const float age = (time - StrikeStart - 0.05f - 0.035f * static_cast<float>(k % 6)) / 0.30f;
                const float angle = hash01(seed, k, 953) * 2.0f * PI;
                const float up = hash01(seed, k, 967);
                const Vector3 out{std::cos(angle), 0.35f + 0.9f * up, std::sin(angle)};
                const float size = width * 9.0f;
                if (k < 5) {
                    const Vector3 low{target.x + out.x * size * 0.8f, target.y + (up - 0.6f) * size, target.z + out.z * size * 0.8f};
                    lightning.arc(target, low, width * 0.6f, 0.45f, seed + 601 * (k + 1), blow);
                }
                if (age > 0.0f && age < 1.0f) {
                    Vector3 spark = Vector3Add(target, Vector3Scale(out, size * 1.3f * age));
                    spark.y -= size * 1.5f * age * age;
                    lightning.glow(spark, 0.034f, Lightning::Core, 1.4f * (1.0f - age));
                }
            }
        }
    }

    int StormLevel(const scene::AgentMotion &motion) {
        if (!motion.body || motion.body->bolt.mouth < 0) {
            return 0;
        }
        // The new level only shows once the new body is there.
        const int level = static_cast<int>(motion.level) - (motion.evolution ? 1 : 0);
        return std::clamp(level, 1, static_cast<int>(levels.size()));
    }

    float StormCharge(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return ramp(time, 0.02f, StrikeStart) * (1.0f - ramp(time, StrikeEnd - 0.05f, StrikeEnd + 0.18f));
    }

    float StormStrike(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return ramp(time, StrikeStart - 0.01f, StrikeStart + 0.02f) * (1.0f - ramp(time, StrikeEnd - 0.06f, StrikeEnd + 0.04f));
    }

    Vector3 StormTarget(const FrameView &view, const scene::AgentMotion &motion) {
        const auto &voltage = levels[static_cast<std::size_t>(std::max(StormLevel(motion), 1) - 1)];
        const float facing = motion.facing * DEG2RAD;
        const Vector3 ahead{std::sin(facing) * voltage.reach, 0.0f, std::cos(facing) * voltage.reach};
        Vector3 target = motion.aim.value_or(Vector3Add(motion.current, ahead));
        target.y = view.terrain.heightAt(target.x, target.z) + 0.24f;
        return target;
    }

    void DrawStorm(const FrameView &view, const float night) {
        std::vector<Charged> monsters;
        // Strength: how much of its lightning a monster has. It comes after the body, and dies before it.
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float strength) {
            if (StormLevel(motion) == 0 || strength <= 0.0f) {
                return;
            }
            // The pose is shared by all the monsters of the same kind: it is set again for each of them.
            view.creatures.setPose(*motion.body, FrameView::agentPose(motion));
            Voltage voltage = levels[static_cast<std::size_t>(StormLevel(motion) - 1)];
            voltage.halo *= strength;
            voltage.arcs *= strength;
            voltage.sparks = static_cast<int>(static_cast<float>(voltage.sparks) * strength);
            monsters.push_back({
                .points = place(*motion.body, feet, motion.facing, motion.growth),
                .voltage = voltage,
                .target = StormTarget(view, motion),
                .time = attackTime(motion),
                .charge = StormCharge(motion),
                .strike = StormStrike(motion),
                .seed = static_cast<int>(id) * 101
            });
        };
        for (const auto &[id, agent]: view.snapshot.agents) {
            if (const auto it = view.scene.motions().find(id); it != view.scene.motions().end()) {
                add(id, it->second, view.agentFeet(id, agent), ramp(scene::Presence(it->second), 0.7f, 1.0f));
            }
        }
        for (const auto &corpse: view.scene.corpses()) {
            add(corpse.id, corpse.motion, view.corpseFeet(corpse),
                corpse.peaceful ? ramp(scene::Presence(corpse), 0.4f, 1.0f) : 1.0f - ramp(corpse.age, 0.0f, 0.6f));
        }
        if (monsters.empty()) {
            return;
        }

        const auto drawAll = [&](const Lightning &lightning) {
            for (const auto &monster: monsters) {
                drawBody(view, lightning, monster, night);
                if (monster.strike > 0.0f || monster.time > StrikeStart) {
                    drawStrike(lightning, monster, night);
                }
            }
        };
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        drawAll({view, false});
        EndBlendMode();
        const AdditiveScope additive;
        drawAll({view, true});
    }
}
