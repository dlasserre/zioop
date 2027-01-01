#include "zioop/gui/render/effects/dragon/dragon_embers.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        void drawPuff(const FrameView &view, const Vector3 from, const Vector3 push, const float size,
                       const float age, const float alpha) {
            if (age <= 0.0f || age >= 1.0f) {
                return;
            }
            Vector3 position = Vector3Add(from, Vector3Scale(push, 1.0f - (1.0f - age) * (1.0f - age)));
            position.y += size * 2.6f * age;
            DrawBillboard(view.camera, view.assets.glow(), position, size * (0.5f + 1.5f * age),
                          Fade(Color{128, 122, 120, 255}, alpha * (1.0f - age) * std::min(age * 6.0f, 1.0f)));
        }
    }

    void DrawDragonSmoke(const FrameView &view, const Dragon &dragon) {
        const auto &points = dragon.points;
        const float cycle = std::fmod(view.elapsed + static_cast<float>(dragon.seed) * 0.37f, 3.1f);
        for (int k = 0; k < 4; ++k) {
            const float age = (cycle - 0.10f * static_cast<float>(k)) / 1.1f;
            const Vector3 push = Vector3Scale(points.forward, points.height * 0.22f);
            for (const Vector3 &nose: points.nose) {
                drawPuff(view, nose, push, points.height * 0.09f, age, 0.13f);
            }
            if (dragon.time > Dragon::BREATH_END - 0.12f) {
                drawPuff(view, points.mouth, Vector3Scale(points.forward, dragon.fierceness.reach * 0.5f),
                          points.height * 0.20f, (dragon.time - Dragon::BREATH_END + 0.12f - 0.03f * static_cast<float>(k)) / 0.36f,
                          0.30f);
            }
        }
    }

    void DrawDragonEmbers(const FrameView &view, const Dragon &dragon, const float night) {
        const auto &[points, fierceness, time, charge, seed] = dragon;
        const auto glow = [&](const Vector3 position, const float size, const Color color, const float alpha) {
            DrawBillboard(view.camera, view.assets.glow(), position, size, Fade(color, std::min(alpha, 1.0f)));
        };
        const float beat = 0.85f + 0.15f * std::sin(view.elapsed * 8.0f + static_cast<float>(seed));
        if (fierceness.halo > 0.0f) {
            const Vector3 top = Vector3Lerp(points.center, points.crest[0], 0.6f);
            glow(top, points.height * 1.9f, {255, 110, 35, 255}, fierceness.halo * beat * (0.45f + 0.75f * night));
        }
        for (int k = 0; k < fierceness.embers; ++k) {
            const float offset = world::hash01(seed, k, 841);
            const float life = std::fmod(view.elapsed * (0.45f + 0.35f * offset) + offset * 7.0f, 1.0f);
            const float turn = view.elapsed * 2.4f + offset * 20.0f;
            Vector3 ember = points.crest[static_cast<std::size_t>(k) % points.crest.size()];
            ember.x += 0.035f * std::sin(turn) + points.wind.x * life * 0.3f;
            ember.y += life * points.height * 0.75f;
            ember.z += 0.035f * std::cos(turn * 0.8f) + points.wind.z * life * 0.3f;
            glow(ember, 0.022f * (1.2f - life * 0.6f), {255, 165, 60, 255}, 1.3f * (1.0f - life));
        }

        if (time < Dragon::BREATH_START) {
            return;
        }
        const float light = Ramp(time, Dragon::BREATH_START, Dragon::BREATH_START + 0.05f) * (1.0f - Ramp(time, Dragon::BREATH_END, Dragon::BREATH_END + 0.12f));
        glow(points.mouth, fierceness.breath * 2.2f, {255, 170, 70, 255}, 0.4f * light);
        glow(Vector3Add(points.mouth, Vector3Scale(points.forward, fierceness.reach * 0.55f)),
             fierceness.reach * 1.3f, {255, 105, 30, 255}, light * (0.12f + 0.20f * night));
        for (int k = 0; k < fierceness.puffs; ++k) {
            const float leave = Dragon::BREATH_START + world::hash01(seed, k, 853) * (Dragon::BREATH_END - Dragon::BREATH_START);
            const float age = (time - leave) / 0.32f;
            if (age <= 0.0f || age >= 1.0f) {
                continue;
            }
            const auto jitter = [&](const int number) { return world::hash01(seed + k, number, 857) - 0.5f; };
            Vector3 spark = Vector3Add(points.mouth, Vector3Scale(points.forward, fierceness.reach * 1.2f * age));
            spark.x += jitter(0) * 0.5f * age * fierceness.reach;
            spark.y += (0.35f * jitter(1) + 0.12f - 0.35f * age) * age * fierceness.reach;
            spark.z += jitter(2) * 0.5f * age * fierceness.reach;
            glow(spark, 0.024f, {255, 190, 90, 255}, 1.4f * (1.0f - age));
        }
    }
}
