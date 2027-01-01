#include "zioop/gui/render/effects/forge/golem_fire.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/steam.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr float GRAVITY = 2.6f;
    }

    void DrawGolemFire(const FrameView &view, const Golem &golem, const float night, const bool light) {
        const auto &furnace = golem.furnace;
        const auto glow = [&](const Vector3 position, const float size, const Color color, const float strength) {
            if (light) {
                DrawBillboard(view.camera, view.assets.glow(), position, size, Fade(color, std::clamp(strength, 0.0f, 1.0f)));
            }
        };
        const float beat = 0.85f + 0.15f * std::sin(view.elapsed * 2.6f + static_cast<float>(golem.seed));
        const float shine = golem.strength * (0.16f + 0.30f * night);
        glow(golem.heart, golem.height * furnace.halo * (1.0f + 0.5f * golem.charge), EMBER_ORANGE, shine * beat + 0.3f * golem.charge);
        glow(golem.mouth, golem.height * 0.45f, EMBER_ORANGE, 0.5f * golem.charge);
        glow(golem.fist, golem.height * 0.55f, EMBER_ORANGE, 0.9f * golem.charge);
        glow(golem.fist, golem.height * 0.22f, EMBER_WHITE, golem.charge);

        for (int k = 0; k < furnace.embers; ++k) {
            const float clock = view.elapsed * (0.45f + 0.35f * world::hash01(golem.seed, k, 1097)) + world::hash01(golem.seed, k, 1103) * 7.0f;
            const float life = clock - std::floor(clock);
            const float turn = view.elapsed * 2.2f + static_cast<float>(k) * 2.4f;
            Vector3 ember = golem.steam[static_cast<std::size_t>(k) % golem.steam.size()];
            ember.x += 0.05f * std::sin(turn) * life - golem.forward.x * golem.walk * golem.height * 0.6f * life;
            ember.y += golem.height * 0.7f * life;
            ember.z += 0.05f * std::cos(turn * 0.8f) * life - golem.forward.z * golem.walk * golem.height * 0.6f * life;
            glow(ember, 0.024f * (1.2f - 0.6f * life), {255, 165, 60, 255}, 1.3f * golem.strength * (1.0f - life));
        }

        const float since = golem.time - Golem::STRIKE_START;
        if (since <= 0.0f) {
            return;
        }
        const Vector3 way = Vector3Subtract(golem.target, golem.fist);
        for (int k = 0; k < furnace.sparks; ++k) {
            const auto jitter = [&](const int number) { return world::hash01(golem.seed + k, number, 1109) - 0.5f; };
            if (k % 3 == 0) {
                const float life = (since - 0.10f * world::hash01(golem.seed, k, 1117)) / 0.09f;
                if (life > 0.0f && life < 1.0f) {
                    const float wide = furnace.blow * 0.8f;
                    const Vector3 end = Vector3Add(way, {jitter(0) * wide, jitter(1) * wide, jitter(2) * wide});
                    DrawHotSpark(view, Vector3Add(golem.fist, Vector3Scale(end, life)), Vector3Scale(end, 9.0f), 0.030f, 1.0f, light);
                }
            }
            const float age = since - 0.03f - 0.10f * world::hash01(golem.seed, k, 1123);
            const float life = age / (0.28f + 0.22f * world::hash01(golem.seed, k, 1129));
            if (life > 0.0f && life < 1.0f) {
                const float angle = world::hash01(golem.seed, k, 1151) * 2.0f * PI;
                const float push = furnace.blow * (2.2f + 3.4f * world::hash01(golem.seed, k, 1153));
                const Vector3 start{std::cos(angle) * push, (0.35f + 0.9f * world::hash01(golem.seed, k, 1163)) * push, std::sin(angle) * push};
                const Vector3 speed{start.x, start.y - 2.0f * GRAVITY * age, start.z};
                Vector3 spark = Vector3Add(golem.target, Vector3Scale(start, age));
                spark.y = std::max(spark.y - GRAVITY * age * age, view.terrain.heightAt(spark.x, spark.z) + 0.01f);
                DrawHotSpark(view, spark, speed, 0.026f * (1.2f - 0.7f * life), 1.3f * (1.0f - life * life), light);
            }
        }
        const float flash = golem.strike * (1.0f - Ramp(since, 0.03f, 0.20f));
        const Vector3 middle = Vector3Add(golem.target, {0.0f, 0.4f * furnace.blow, 0.0f});
        glow(middle, furnace.blow * 2.2f, EMBER_ORANGE, (0.45f + 0.25f * night) * golem.strike);
        glow(middle, furnace.blow * 1.5f, EMBER_WHITE, flash);
    }
}
