#include "zioop/gui/render/effects/lantern_light.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"

import std;


namespace gui::render {
    namespace {
        constexpr float Leave = 0.24f; // In seconds, inside the attack movement: the lights fly away,
        constexpr float Land = 0.40f;  // then reach the target.
        constexpr Color White{255, 240, 205, 255};
        constexpr Color Warm{255, 125, 35, 255}; // Halos: deeper than the light, so the flame keeps its colour.
        constexpr Color Deep{225, 45, 125, 255}; // Drawn under the light: it shows in front of a bright sky.

        // What changes from one level to the next. Sizes are for a monster one unit tall.
        struct Lamp {
            float halo;    // Around the flame.
            int fireflies; // They turn around the bell.
            int lights;    // They fly to the target.
            float size;    // Of these lights, in cells.
            float reach;   // Length of the blow without a target, in cells.
        };

        constexpr std::array<Lamp, 4> levels{{
            {.halo = 0.75f, .fireflies = 3, .lights = 4, .size = 0.085f, .reach = 0.45f},
            {.halo = 0.85f, .fireflies = 6, .lights = 7, .size = 0.095f, .reach = 0.55f},
            {.halo = 0.95f, .fireflies = 11, .lights = 12, .size = 0.105f, .reach = 0.68f},
            {.halo = 1.05f, .fireflies = 18, .lights = 20, .size = 0.115f, .reach = 0.80f}
        }};

        float attackTime(const scene::AgentMotion &motion) {
            const bool attacking = motion.animation >= 0 && motion.animation == motion.body->attackAnimation;
            return attacking ? static_cast<float>(motion.frame) / 60.0f + motion.animationTimer : -1.0f;
        }

        struct Jellyfish {
            Vector3 feet{};
            Vector3 flame{};
            Vector3 tip{}; // Top of the flame.
            std::vector<Vector3> hands{};
            std::vector<Vector3> drops{};
            Vector3 target{};
            float height{};
            Lamp lamp{};
            float strength{1.0f}; // How much of its light it has.
            float time{-1.0f};    // Since the start of the attack, below 0 when there is none.
            float charge{};
            int seed{};

            [[nodiscard]] float chance(const int k, const unsigned number) const { return hash01(seed + k * 31, k, number); }
        };

        // Puts the lights of a monster in the world, for the pose of this picture.
        void place(const FrameView &view, Jellyfish &jelly, const scene::AgentMotion &motion) {
            const auto &sockets = motion.body->lamp;
            const std::vector<Vector3> bones = BonePlaces(view, motion, jelly.feet);
            const auto at = [&](const int bone) { return bones[static_cast<std::size_t>(bone)]; };
            jelly.flame = at(sockets.flame);
            jelly.tip = at(sockets.tip);
            std::ranges::transform(sockets.hands, std::back_inserter(jelly.hands), at);
            std::ranges::transform(sockets.drops, std::back_inserter(jelly.drops), at);
        }

        // Fireflies live around the bell. Each one follows its own slow curve.
        void drawFireflies(const FrameView &view, const Jellyfish &jelly) {
            for (int k = 0; k < jelly.lamp.fireflies; ++k) {
                const float clock = view.elapsed * (0.35f + 0.30f * jelly.chance(k, 1487)) + 40.0f * jelly.chance(k, 1489);
                const float turn = k % 2 == 0 ? clock : -clock;
                const float radius = jelly.height * (0.42f + 0.22f * jelly.chance(k, 1493) + 0.07f * std::sin(clock * 2.3f));
                const float up = jelly.height * (0.25f + 0.85f * jelly.chance(k, 1499) + 0.09f * std::sin(clock * 1.7f));
                const Vector3 position = Vector3Add(jelly.feet, Around(turn, radius, up));
                const float blink = 0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin(clock * 4.1f), 2.0f);
                const Color color = k % 3 == 2 ? LanternPink : LanternGold;
                DrawGlow(view, position, 0.052f, color, 0.55f * blink * jelly.strength);
                DrawGlow(view, position, 0.017f, White, 1.2f * blink * jelly.strength);
            }
        }

        void drawHalos(const FrameView &view, const Jellyfish &jelly, const float night) {
            const float beat = 0.88f + 0.12f * std::sin(view.elapsed * 2.1f + static_cast<float>(jelly.seed));
            const float shine = jelly.strength * (0.10f + 0.36f * night) * beat;
            const Vector3 middle = Vector3Lerp(jelly.flame, jelly.tip, 0.5f);
            DrawGlow(view, middle, jelly.height * jelly.lamp.halo * (1.0f + 0.35f * jelly.charge), Warm, shine + 0.35f * jelly.charge);
            DrawGlow(view, middle, jelly.height * 0.30f, White, 0.9f * jelly.charge);
            for (const Vector3 &hand: jelly.hands) {
                DrawGlow(view, hand, jelly.height * 0.42f, Warm, 1.3f * shine + 0.4f * jelly.charge);
            }
            for (const Vector3 &drop: jelly.drops) {
                DrawGlow(view, drop, jelly.height * 0.15f, Warm, 1.6f * shine + 0.4f * jelly.charge);
            }
            // The light gathers in the flame before the blow.
            for (int k = 0; jelly.charge > 0.0f && k < 6 + 2 * jelly.lamp.lights; ++k) {
                const float life = (jelly.time - 0.12f * jelly.chance(k, 1511)) / 0.15f;
                if (life > 0.0f && life < 1.0f) {
                    const float angle = jelly.chance(k, 1523) * 2.0f * PI + 1.5f * life;
                    const Vector3 start = Around(angle, jelly.height * 0.75f, jelly.height * (jelly.chance(k, 1531) - 0.35f));
                    DrawGlow(view, Vector3Add(middle, Vector3Scale(start, 1.0f - life * life)), 0.035f, LanternGold, life);
                }
            }
        }

        // Lights leave the flame, the hands and the pearls. Each one draws a curve in the air, then they all land together.
        void drawFlight(const FrameView &view, const Jellyfish &jelly, const bool light) {
            if (jelly.time < Leave || jelly.time > Land + 0.20f) {
                return;
            }
            std::vector<Vector3> sources{jelly.tip};
            sources.append_range(jelly.hands);
            sources.append_range(jelly.drops);
            constexpr int steps = 14;
            for (int k = 0; k < jelly.lamp.lights; ++k) {
                const float leave = Leave + 0.06f * jelly.chance(k, 1543);
                const float land = Land + 0.03f * jelly.chance(k, 1549);
                const float flight = (jelly.time - leave) / (land - leave);
                const float head = std::clamp(flight, 0.0f, 1.0f), tail = std::max(0.0f, flight - 0.75f);
                if (flight <= 0.0f || tail >= 1.0f) {
                    continue;
                }
                const Vector3 from = sources[static_cast<std::size_t>(k) % sources.size()];
                const Vector3 way = Vector3Subtract(jelly.target, from);
                const float far = Vector3Length(way);
                const Vector3 side = Vector3Normalize({way.z, 0.0f, -way.x});
                // Two pulls bend the way: out of the bell first, then back on the target.
                const Vector3 bend = Vector3Add(Vector3Scale(side, far * 1.5f * (jelly.chance(k, 1553) - 0.5f)),
                                                {0.0f, far * (0.05f + 0.75f * jelly.chance(k, 1559)), 0.0f});
                std::vector<Vector3> points;
                std::vector<float> widths;
                for (int step = 0; step <= steps; ++step) {
                    const float part = static_cast<float>(step) / steps;
                    const float t = std::pow(tail + (head - tail) * part, 1.4f);
                    points.push_back(Vector3Add(Vector3Add(from, Vector3Scale(way, t)), Vector3Scale(bend, 4.0f * t * (1.0f - t))));
                    widths.push_back(jelly.lamp.size * 0.75f * part);
                }
                const Color color = k % 3 == 2 ? LanternPink : LanternGold;
                DrawBand(view, points, widths, light ? color : Fade(Deep, 0.8f));
                if (!light) {
                    continue;
                }
                std::ranges::for_each(widths, [](float &width) { width *= 0.40f; });
                DrawBand(view, points, widths, White);
                if (flight < 1.0f) {
                    DrawGlow(view, points.back(), jelly.lamp.size * 2.4f, color, 0.8f);
                    DrawGlow(view, points.back(), jelly.lamp.size, White, 1.0f);
                }
            }
        }
    }

    int LanternLevel(const scene::AgentMotion &motion) {
        if (!motion.body || motion.body->lamp.mouth < 0) {
            return 0;
        }
        // The new level only shows once the new body is there.
        const int level = static_cast<int>(motion.level) - (motion.evolution ? 1 : 0);
        return std::clamp(level, 1, static_cast<int>(levels.size()));
    }

    float LanternCharge(const scene::AgentMotion &motion) {
        const float time = attackTime(motion);
        return Ramp(time, 0.02f, Leave) * (1.0f - Ramp(time, Leave + 0.04f, Leave + 0.30f));
    }

    float LanternStrike(const scene::AgentMotion &motion) {
        return Wave(attackTime(motion), Land - 0.04f, Land, Land + 0.06f, Land + 0.28f);
    }

    Vector3 LanternTarget(const FrameView &view, const scene::AgentMotion &motion) {
        const float reach = levels[static_cast<std::size_t>(std::max(LanternLevel(motion), 1) - 1)].reach;
        const float facing = motion.facing * DEG2RAD;
        const Vector3 ahead{std::sin(facing) * reach, 0.0f, std::cos(facing) * reach};
        Vector3 target = motion.aim.value_or(Vector3Add(motion.current, ahead));
        target.y = view.terrain.heightAt(target.x, target.z) + 0.24f;
        return target;
    }

    void DrawLantern(const FrameView &view, const float night) {
        std::vector<Jellyfish> jellies;
        // Strength: how much of its light a monster has. It comes after the body, and dies before it.
        const auto add = [&](const std::size_t id, const scene::AgentMotion &motion, const Vector3 feet, const float strength) {
            if (LanternLevel(motion) == 0 || strength <= 0.0f) {
                return;
            }
            Jellyfish jelly{
                .feet = feet,
                .target = LanternTarget(view, motion),
                .height = motion.body->height * motion.growth,
                .lamp = levels[static_cast<std::size_t>(LanternLevel(motion) - 1)],
                .strength = strength,
                .time = attackTime(motion),
                .charge = LanternCharge(motion),
                .seed = static_cast<int>(id) * 101
            };
            place(view, jelly, motion);
            jellies.push_back(std::move(jelly));
        };
        for (const auto &[id, agent]: view.snapshot.agents) {
            if (const auto it = view.scene.motions().find(id); it != view.scene.motions().end()) {
                add(id, it->second, view.agentFeet(id, agent), Ramp(scene::Presence(it->second), 0.75f, 1.0f));
            }
        }
        for (const auto &corpse: view.scene.corpses()) {
            add(corpse.id, corpse.motion, view.corpseFeet(corpse),
                corpse.peaceful ? Ramp(scene::Presence(corpse), 0.4f, 1.0f) : 1.0f - Ramp(corpse.age, 0.0f, 0.6f));
        }
        if (jellies.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &jelly: jellies) {
            drawFlight(view, jelly, false);
        }
        EndBlendMode();
        const AdditiveScope additive;
        for (const auto &jelly: jellies) {
            drawHalos(view, jelly, night);
            drawFireflies(view, jelly);
            drawFlight(view, jelly, true);
        }
    }
}
