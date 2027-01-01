#include "zioop/gui/render/effects/life/forge_passage.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/steam.hpp"

import std;

namespace gui::render {
    void drawForgeSteam(const FrameView &view, const Passage &passage, const float night) {
        const float height = passage.height;
        for (int k = 0; k < 10 + 7 * passage.level; ++k) {
            const Particle cloud = passage.birth ? fromBody(passage, k, 0.75f, 1.15f, 0.8f) : fromBody(passage, k, 0.0f, 0.9f, 0.9f);
            if (cloud.alive()) {
                const float far = height * (0.5f + 0.5f * cloud.random) * std::sqrt(cloud.life);
                const Vector3 position = Vector3Add(cloud.origin, around(cloud.turn, far, height * 0.7f * cloud.life * cloud.life));
                drawSteam(view, position, height * (0.22f + 0.60f * cloud.life), 0.40f * cloud.fade(), night);
            }
        }
    }

    void drawForgeSparks(const FrameView &view, const Passage &passage, const float night, const bool light) {
        const float height = passage.height;
        const float end = passage.birth ? 0.95f : 1.0f;
        for (int k = 0; k < 40 + 30 * passage.level; ++k) {
            const Particle spark = fromBody(passage, k + 200, 0.05f, end, 0.55f);
            if (spark.alive()) {
                const float time = spark.life * 0.45f;
                const float push = height * (0.9f + 1.6f * spark.random);
                const Vector3 start = around(spark.turn, push, height * (1.0f + 1.8f * spark.random));
                const Vector3 speed{start.x, start.y - 5.2f * time, start.z};
                Vector3 position = Vector3Add(spark.origin, Vector3Scale(start, time));
                position.y = std::max(position.y - 2.6f * time * time, passage.feet.y + 0.01f);
                drawHotSpark(view, position, speed, 0.022f, 1.6f * (1.0f - spark.life), light);
            }
        }
        if (!light) {
            return;
        }
        const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.55f, 0.0f});
        const float work = passage.birth ? wave(passage.age, 0.0f, 0.3f, 0.9f, 1.4f) : wave(passage.age, 0.0f, 0.3f, 0.9f, 1.6f);
        drawGlow(view, heart, height * 1.2f, {255, 105, 30, 255}, (0.25f + 0.30f * night) * work);
        const float flash = passage.birth ? wave(passage.age, 0.85f, 0.95f, 1.0f, 1.45f) : wave(passage.age, 0.0f, 0.06f, 0.1f, 0.5f);
        drawGlow(view, heart, height * 1.1f, {255, 205, 130, 255}, 0.8f * flash);
    }
}
