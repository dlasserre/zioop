#include "zioop/gui/render/effects/life/storm_passage.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        void drawBodyArcs(const Lightning &lightning, const Passage &passage, const int count, const float strength) {
            const int beat = static_cast<int>(passage.age * 14.0f);
            for (int k = 0; strength > 0.0f && k < count; ++k) {
                const auto pick = [&](const unsigned number) {
                    const float chance = world::hash01(passage.seed + beat * 13, k, number);
                    return passage.points[static_cast<std::size_t>(chance * 0.999f * static_cast<float>(passage.points.size()))];
                };
                lightning.arc(pick(1039), pick(1049), passage.height * 0.040f, 0.45f, passage.seed + 37 * k, strength);
            }
        }

        void drawSkyBolt(const Lightning &lightning, const Passage &passage, const Vector3 foot, const float width,
                         const float strength) {
            constexpr int parts = 6;
            constexpr float reach = 5.5f;
            Vector3 last = foot;
            for (int k = 1; k <= parts; ++k) {
                const auto jitter = [&](const unsigned number) { return world::hash01(passage.seed, k, number) - 0.5f; };
                const float up = reach * static_cast<float>(k) / static_cast<float>(parts);
                const Vector3 next = Vector3Add(foot, {jitter(1051) * 0.9f, up, jitter(1061) * 0.9f});
                const float left = strength * (1.0f - 0.75f * static_cast<float>(k) / static_cast<float>(parts));
                lightning.arc(last, next, width, 0.20f, passage.seed + 71 * k, left);
                lightning.arc(last, next, width * 0.5f, 0.38f, passage.seed + 83 * k, 0.6f * left);
                if (k <= passage.level + 1) {
                    const Vector3 side{jitter(1063) * 1.7f, -0.35f * reach / parts, jitter(1069) * 1.7f};
                    lightning.arc(next, Vector3Add(next, side), width * 0.45f, 0.35f, passage.seed + 97 * k, 0.6f * left);
                }
                last = next;
            }
        }
    }

    void DrawStormBirth(const Lightning &lightning, const Passage &passage, const float night) {
        const auto level = static_cast<float>(passage.level);
        const float reach = 0.20f + 0.07f * level;
        const Vector3 ground = Vector3Add(passage.feet, {0.0f, 0.03f, 0.0f});

        const float crackle = Wave(passage.age, 0.0f, 0.15f, BOLT_FALL + 0.10f, BOLT_FALL + 0.35f);
        for (int k = 0; k < 3 + 2 * passage.level; ++k) {
            const float angle = static_cast<float>(k) * 2.4f + std::floor(passage.age * 9.0f) * 0.7f;
            const Vector3 end = Vector3Add(ground, Around(angle, reach * (0.4f + 0.6f * crackle), 0.02f));
            lightning.arc(ground, end, 0.012f + 0.003f * level, 0.40f, passage.seed + 43 * k, 0.9f * crackle);
        }

        const float since = passage.age - BOLT_FALL;
        const float strike = Ramp(since, 0.0f, 0.02f) * (1.0f - Ramp(since, 0.26f, 0.38f));
        const float flash = strike * (0.72f + 0.28f * std::cos(since * 2.0f * PI / 0.12f));
        if (strike > 0.0f) {
            drawSkyBolt(lightning, passage, ground, 0.016f + 0.015f * level, flash);
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.45f, 0.0f});
            lightning.glow(heart, 0.7f + 0.35f * level, Lightning::Cold, (0.45f + 0.3f * night) * flash);
            lightning.glow(ground, 0.25f + 0.12f * level, Lightning::Core, flash);
        }
        const float wide = since / 0.42f;
        if (wide > 0.0f && wide < 1.0f) {
            constexpr int sides = 12;
            const float radius = (0.30f + 0.16f * level) * std::sqrt(wide);
            for (int k = 0; k < sides; ++k) {
                const auto corner = [&](const int number) {
                    return Vector3Add(ground, Around(static_cast<float>(number) * 2.0f * PI / sides, radius, 0.0f));
                };
                lightning.arc(corner(k), corner(k + 1), 0.022f, 0.16f, passage.seed + 59 * k, 0.8f * (1.0f - wide));
            }
        }
        drawBodyArcs(lightning, passage, 2 + 2 * passage.level, 0.9f * Wave(passage.age, 0.45f, 0.6f, 1.15f, 1.65f));
        for (int k = 0; k < 12 + 12 * passage.level; ++k) {
            const Particle spark = FromBody(passage, k, BOLT_FALL, 1.0f, 0.5f);
            if (spark.alive()) {
                const float far = reach * 1.8f * (1.0f - spark.life) * (1.0f - spark.life);
                const Vector3 position = Vector3Add(spark.origin, Around(spark.turn + spark.life * 2.0f, far, far * (0.6f - spark.random)));
                lightning.glow(position, 0.030f, passage.color, 1.8f * std::min(spark.life * 5.0f, 1.0f) * (1.0f - spark.life * 0.6f));
            }
        }
    }

    void DrawStormDeath(const Lightning &lightning, const Passage &passage, const float night) {
        const auto level = static_cast<float>(passage.level);
        drawBodyArcs(lightning, passage, 1 + 2 * passage.level, 0.9f * Wave(passage.age, 0.0f, 0.1f, 0.6f, 1.2f));
        const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.3f, 0.0f});
        lightning.glow(heart, passage.height * 2.4f, {35, 200, 210, 255},
                       (0.18f + 0.26f * night) * Wave(passage.age, 0.0f, 0.4f, 0.9f, 1.6f));
        for (int k = 0; k < 20 + 22 * passage.level; ++k) {
            const Particle spark = FromBody(passage, k, 0.0f, 1.1f, 0.85f);
            if (spark.alive()) {
                const float up = spark.life * spark.life * (1.0f + 0.35f * level) * (0.7f + 0.6f * spark.random);
                const Vector3 position = Vector3Add(spark.origin, Around(spark.turn + 5.0f * spark.life, 0.10f * spark.life * (1.0f - spark.life), up));
                lightning.glow(position, 0.028f, passage.color, 1.9f * spark.fade());
            }
        }
        const float since = passage.age - LAST_SPARK;
        const float strike = Ramp(since, 0.0f, 0.03f) * (1.0f - Ramp(since, 0.14f, 0.32f));
        if (strike > 0.0f) {
            const Vector3 foot = Vector3Add(passage.feet, {0.0f, 0.05f, 0.0f});
            drawSkyBolt(lightning, passage, foot, 0.008f + 0.009f * level, strike);
            lightning.glow(foot, 0.35f + 0.20f * level, Lightning::Cold, (0.5f + 0.3f * night) * strike);
        }
    }
}
