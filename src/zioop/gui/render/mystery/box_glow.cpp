#include "zioop/gui/render/mystery/box_glow.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/mystery/box_pose.hpp"
#include "zioop/gui/render/mystery/box_timing.hpp"
#include "zioop/gui/render/mystery/light_shapes.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    void drawSpawnLight(const FrameView &view, const scene::MysteryBox &box, const Vector3 ground, const Vector3 core) {
        const auto &[color, pale, rays, sparks, force] = styleOf(box);
        const float drawn = ramp(box.age, 0.0f, 0.6f);
        drawGroundRing(view, ground, 0.10f + 0.34f * drawn, 0.12f, Fade(color, std::min(0.9f * force * wave(box.age, 0.0f, 0.3f, 1.7f, 2.4f), 1.0f)));
        const float column = wave(box.age, 0.15f, 0.7f, 1.6f, 2.2f) * force;
        const float height = (1.4f + 0.6f * force) * ramp(box.age, 0.15f, 1.0f);
        drawLightColumn(view, ground, 0.36f, 0.30f, height, color, 0.42f * column, 0.0f);
        drawLightColumn(view, ground, 0.17f, 0.10f, height * 1.15f, pale, 0.30f * column, 0.0f);
        drawDriftingDust(view, ground, sparks, 0.8f, 0.03f, 1.15f, 0.44f, 0.12f, 61, color, pale, wave(box.age, 0.15f, 0.5f, 1.6f, 1.95f));
        drawGlow(view, core, 0.5f, color, 0.35f * column);
    }

    void drawIdleLight(const FrameView &view, const scene::MysteryBox &box, const Vector3 ground, const Vector3 core, const float strength) {
        const auto &[color, pale, rays, sparks, force] = styleOf(box);
        const float breath = 0.8f + 0.2f * std::sin(view.elapsed * 2.4f + box.cell.x);
        drawLightColumn(view, ground, 0.37f, 0.14f, core.y - ground.y, color, 0.26f * strength * breath * force, 0.05f * strength);
        const float beat = view.elapsed * 0.45f + box.cell.x * 0.37f;
        const float wave = beat - std::floor(beat);
        drawGroundRing(view, ground, 0.12f + 0.42f * wave, 0.10f, Fade(color, std::min(0.75f * strength * force * 4.0f * wave * (1.0f - wave) * (1.0f - wave), 1.0f)));
        drawDriftingDust(view, ground, sparks / 2, 0.32f, 0.05f, 1.05f, 0.34f, 0.42f, 83, color, pale, 0.75f * strength);
        drawGlow(view, core, 0.7f * breath + 0.2f, color, 0.24f * strength * force);
    }

    void drawOpenLight(const FrameView &view, const scene::MysteryBox &box, const Vector3 core, const float strength) {
        const auto &[color, pale, rays, sparks, force] = styleOf(box);
        for (int k = 0; k < rays; ++k) {
            const float seed = world::hash01(k, 7, 97);
            const float angle = static_cast<float>(k) * 2.0f * PI / static_cast<float>(rays) + view.elapsed * 0.35f;
            const float beat = 0.6f + 0.4f * std::sin(view.elapsed * (1.6f + seed) + seed * 9.0f);
            const float lean = 0.22f + 0.30f * seed;
            const Vector3 way = Vector3Normalize(around(angle, lean, 1.0f));
            const float length = (0.75f + 0.45f * seed) * (0.7f + 0.4f * force) * strength;
            drawLightBeam(view, Vector3Add(core, Vector3Scale(way, 0.05f)), Vector3Add(core, Vector3Scale(way, length)), 0.05f, 0.24f,
                     k % 3 == 0 ? pale : color, 0.55f * beat * strength * force, 0.0f);
        }
        drawGlow(view, core, 0.9f, color, 0.42f * strength * force);
        drawGlow(view, core, 0.36f, pale, 0.55f * strength);
        drawDriftingDust(view, core, sparks / 2, 0.55f, 0.05f, 0.85f, 0.08f, 0.30f, 131, color, pale, strength);
    }

    void drawClosingLight(const FrameView &view, const scene::MysteryBox &box, const Vector3 ground, const Vector3 core) {
        const auto &[color, pale, rays, sparks, force] = styleOf(box);
        const float closing = ramp(box.age, 0.2f, ClosedAt);
        const float column = wave(box.age, 0.05f, 0.4f, 0.95f, 1.35f) * force;
        const float radius = Lerp(0.38f, 0.04f, closing);
        drawLightColumn(view, ground, radius, radius * 0.8f, 1.8f, color, 0.55f * column, 0.0f);
        for (int k = 0; k < sparks; ++k) {
            const float late = 0.35f * world::hash01(k, 5, 151);
            const float way = ramp(box.age, 0.05f + late, 0.70f + late);
            const Vector3 from = Vector3Add(core, around(static_cast<float>(k) * 2.39996f + way * 2.5f, 0.62f * (1.0f - way), (world::hash01(k, 6, 151) - 0.4f) * 0.8f * (1.0f - way)));
            drawGlow(view, from, 0.07f, k % 3 == 0 ? pale : color, 3.6f * way * (1.0f - way));
        }
    }

    void drawGiftLight(const FrameView &view, const scene::MysteryBox &box, const Matrix &world, const Vector3 ground) {
        for (std::size_t i = 0; i < box.gifts.size(); ++i) {
            const float age = box.giftAge(i);
            const Color color = giftColor(box.gifts[i]);
            if (const float size = giftSize(age); size > 0.0f) {
                std::array<Vector3, 12> trail{};
                std::array<float, 12> widths{};
                for (std::size_t k = 0; k < trail.size(); ++k) {
                    const float share = static_cast<float>(k) / static_cast<float>(trail.size() - 1);
                    trail[k] = giftPlace(view, box, world, i, std::max(age - 0.26f * share, 0.0f));
                    widths[k] = 0.11f * size * (1.0f - share);
                }
                drawBand(view, trail, widths, Fade(color, 0.7f));
                drawGlow(view, trail[0], 0.34f, color, 0.6f * size);
            }
            const float since = age - CaughtAt;
            if (since >= 0.0f && since < 0.7f) {
                const Vector3 hands = giftPlace(view, box, world, i, CaughtAt);
                drawGlow(view, hands, 0.35f + 0.5f * since, color, 0.75f * fadingFlash(since));
                drawShockRing(view, {hands.x, ground.y, hands.z}, 0.30f, since, 0.5f, color, 0.8f);
                drawSparkBurst(view, hands, 9, 0.30f, 0.35f, since, 0.6f, 211u + static_cast<unsigned>(i), color, WHITE);
            }
        }
    }

    void drawLeakingLight(const FrameView &view, const scene::MysteryBox &box, const Vector3 core) {
        const auto &[color, pale, rays, sparks, force] = styleOf(box);
        const float leak = wave(box.age, 0.08f, 0.6f, OpenedAt, 0.95f);
        for (int k = 0; k < 9 && leak > 0.0f; ++k) {
            const float flicker = world::hash01(k, static_cast<int>(view.elapsed * 14.0f), 173);
            const Vector3 way = Vector3Normalize(around(static_cast<float>(k) * 2.39996f, 1.0f, 0.55f * world::hash01(k, 4, 173)));
            drawLightBeam(view, Vector3Add(core, Vector3Scale(way, 0.16f)), Vector3Add(core, Vector3Scale(way, 0.45f + 0.30f * flicker)), 0.03f, 0.10f,
                     pale, 0.8f * leak * flicker * force, 0.0f);
        }
    }
}
