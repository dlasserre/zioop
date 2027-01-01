#include "zioop/gui/render/effects/dragon/dragon_flames.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/flame.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr float PUFF_LIFE = 0.26f;
        constexpr Vector3 UP{0.0f, 1.0f, 0.0f};
    }

    void DrawBurningBody(const FrameView &view, const Dragon &dragon) {
        const auto &[points, fierceness, time, charge, seed] = dragon;
        const auto burn = [&](const Vector3 tip, const Vector3 outward, const float size, const int number) {
            const float phase = world::hash01(seed, number, 831) * 6.0f;
            const float beat = 0.85f + 0.15f * std::sin(view.elapsed * 7.0f + phase * 5.0f);
            const float length = points.height * size * beat * (1.0f + 0.45f * charge) * (0.85f + 0.05f * phase);
            Vector3 direction = Vector3Add(Vector3Scale(outward, 0.55f), Vector3Scale(UP, 0.75f));
            direction = Vector3Normalize(Vector3Add(direction, points.wind));
            const Vector3 foot = Vector3Subtract(tip, Vector3Scale(direction, length * 0.42f));
            DrawFlame(view, view.terrain.flames().torchFire(), foot, Vector3Scale(direction, length * 1.35f), length * 1.05f,
                      seed * 64 + number, 1.0f);
        };
        const auto outward = [&](const Vector3 tip) {
            return Vector3Normalize(Vector3Subtract(tip, points.center));
        };

        int number = 0;
        for (const Vector3 &tip: points.crest) {
            burn(tip, outward(tip), fierceness.crest, number++);
        }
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

    void DrawBreath(const FrameView &view, const Dragon &dragon) {
        const auto &[points, fierceness, time, charge, seed] = dragon;
        for (int k = 0; k < fierceness.puffs; ++k) {
            const float share = static_cast<float>(k) / static_cast<float>(fierceness.puffs);
            const float age = (time - Dragon::BREATH_START - share * (Dragon::BREATH_END - Dragon::BREATH_START)) / PUFF_LIFE;
            if (age <= 0.0f || age >= 1.0f) {
                continue;
            }
            const auto jitter = [&](const int number) { return world::hash01(seed + k, number, 837) - 0.5f; };
            const Vector3 direction = Vector3Normalize({
                points.forward.x + 0.34f * jitter(0), -0.10f + 0.24f * jitter(1), points.forward.z + 0.34f * jitter(2)
            });
            const float way = fierceness.reach * (1.0f - (1.0f - age) * (1.0f - age));
            Vector3 middle = Vector3Add(points.mouth, Vector3Scale(direction, way));
            middle.y += 0.10f * age * age * fierceness.reach;
            const float width = fierceness.breath * (0.30f + 0.95f * std::sqrt(age));
            const float length = width * 1.5f;
            const float behind = std::min(length * 0.5f, way + length * 0.12f);
            DrawFlame(view, view.terrain.flames().campFire(), Vector3Subtract(middle, Vector3Scale(direction, behind)),
                      Vector3Scale(direction, length), width, seed + k * 7,
                      std::min(age * 9.0f, 1.0f) * std::pow(1.0f - age, 0.55f));
        }
    }
}
