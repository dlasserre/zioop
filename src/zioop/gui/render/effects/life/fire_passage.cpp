#include "zioop/gui/render/effects/life/fire_passage.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"
#include "zioop/gui/render/effects/flame.hpp"

import std;

namespace gui::render {
    namespace {
        void drawEmber(const FrameView &view, const Vector3 position, const float size, const Color color, const float strength,
                       const bool light) {
            drawGlow(view, position, size, light ? color : Color{235, 85, 10, 255}, light ? strength : 0.6f * strength);
        }
    }

    void drawFireSmoke(const FrameView &view, const Passage &passage) {
        if (passage.birth || passage.peaceful || passage.element != Element::Fire) {
            return;
        }
        for (int k = 0; k < 6 + 5 * passage.level; ++k) {
            const Particle smoke = fromBody(passage, k + 700, 0.1f, 1.1f, 0.9f);
            if (smoke.alive()) {
                Vector3 position = smoke.origin;
                position.x += 0.10f * smoke.life;
                position.y += passage.height * 1.1f * smoke.life;
                drawGlow(view, position, passage.height * (0.25f + 0.60f * smoke.life), {70, 64, 62, 255}, 0.28f * smoke.fade());
            }
        }
        for (int k = 0; k < 24 + 18 * passage.level; ++k) {
            const Particle ash = fromBody(passage, k, 0.0f, 1.1f, 0.9f);
            if (ash.alive()) {
                const float swing = ash.turn + ash.life * 5.0f;
                Vector3 position = Vector3Add(ash.origin, around(swing, 0.07f * ash.life, passage.height * (0.35f + 0.9f * ash.random) * ash.life));
                position.x += 0.16f * ash.life * ash.life;
                const auto shade = static_cast<unsigned char>(28.0f + 50.0f * ash.random);
                drawFlake(position, passage.height * (0.014f + 0.016f * ash.random), swing * 2.0f,
                          Fade(Color{shade, shade, shade, 255}, std::min(ash.fade() * 2.2f, 1.0f)));
            }
        }
    }

    void drawFireFlames(const FrameView &view, const Passage &passage) {
        const float height = passage.height;
        if (!passage.birth) {
            const float strength = wave(passage.age, 0.0f, 0.25f, 0.75f, 1.35f);
            const int count = std::min(4 + 3 * passage.level, static_cast<int>(passage.points.size()));
            for (int k = 0; strength > 0.0f && k < count; ++k) {
                const auto point = static_cast<std::size_t>(k) * passage.points.size() / static_cast<std::size_t>(count);
                const float length = height * (0.28f + 0.22f * world::hash01(passage.seed, k, 1019)) * (0.5f + 0.5f * strength);
                const Vector3 foot = Vector3Subtract(passage.points[point], {0.0f, length * 0.25f, 0.0f});
                drawFlame(view, view.terrain.flames().torchFire(), foot, {0.0f, length, 0.0f}, length * 0.8f, passage.seed + k, strength);
            }
            return;
        }
        const int ring = 6 + 3 * passage.level;
        const float opened = 0.17f + 0.055f * static_cast<float>(passage.level);
        const float radius = opened * (1.0f - 0.45f * ramp(passage.age, 0.35f, 0.85f));
        for (int k = 0; k < ring; ++k) {
            const float share = static_cast<float>(k) / static_cast<float>(ring);
            const float strength = wave(passage.age, 0.30f * share, 0.30f * share + 0.14f, 0.80f, 1.25f);
            const float angle = share * 2.0f * PI + passage.age * 1.6f;
            const float length = height * (0.34f + 0.14f * world::hash01(passage.seed, k, 1021)) * (0.4f + 0.6f * strength);
            drawFlame(view, view.terrain.flames().torchFire(), Vector3Add(passage.feet, around(angle, radius, -0.02f)),
                      {0.0f, length, 0.0f}, length * 0.85f, passage.seed + k, strength);
        }
        const float column = wave(passage.age, 0.28f, 0.50f, 0.95f, 1.40f);
        const int flames = 3 + passage.level;
        for (int k = 0; column > 0.0f && k < flames; ++k) {
            const float angle = static_cast<float>(k) * 2.4f + passage.age * 3.0f;
            const float up = height * (0.75f * passage.presence - 0.05f + 0.16f * world::hash01(passage.seed, k, 1031));
            const float length = height * (0.75f + 0.35f * world::hash01(passage.seed, k, 1033));
            drawFlame(view, view.terrain.flames().campFire(), Vector3Add(passage.feet, around(angle, radius * 0.45f, up)),
                      {0.0f, length, 0.0f}, length * 0.62f, passage.seed + 40 + k, 0.85f * column);
        }
    }

    void drawFireSparks(const FrameView &view, const Passage &passage, const float night, const bool light) {
        const float height = passage.height;
        const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.4f, 0.0f});
        const float haze = light ? 0.16f + 0.26f * night : 0.0f;
        if (passage.birth) {
            drawGlow(view, heart, height * 2.6f, {255, 105, 30, 255}, haze * wave(passage.age, 0.05f, 0.5f, 1.0f, 1.6f));
            for (int k = 0; k < 16 + 16 * passage.level; ++k) {
                const Particle ember = fromBody(passage, k, 0.10f, 1.05f, 0.75f);
                if (ember.alive()) {
                    const float radius = (0.14f + 0.06f * static_cast<float>(passage.level)) * (1.1f - 0.5f * ember.life);
                    const Vector3 position = Vector3Add(passage.feet, around(ember.turn + ember.life * 5.0f, radius,
                                                                            height * (0.6f + 1.1f * ember.random) * ember.life));
                    drawEmber(view, position, 0.030f * (1.2f - 0.6f * ember.life), passage.color, 1.6f * ember.fade(), light);
                }
            }
            return;
        }
        drawGlow(view, heart, height * 2.2f, {255, 95, 25, 255}, haze * wave(passage.age, 0.0f, 0.4f, 0.9f, 1.7f));
        for (int k = 0; k < 30 + 30 * passage.level; ++k) {
            const Particle ember = fromBody(passage, k + 300, 0.0f, 1.2f, 0.85f);
            if (ember.alive()) {
                Vector3 position = Vector3Add(ember.origin, around(ember.turn + ember.life * 6.0f, 0.06f * ember.life,
                                                                   height * (0.6f + 1.2f * ember.random) * ember.life));
                position.x += 0.12f * ember.life * ember.life;
                drawEmber(view, position, 0.026f * (1.3f - 0.8f * ember.life), passage.color, 1.7f * ember.fade(), light);
            }
        }
    }
}
