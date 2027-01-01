#include "zioop/gui/render/mystery/light_shapes.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    void DrawLightBeam(const FrameView &view, const Vector3 from, const Vector3 to, const float widthFrom, const float widthTo,
                         const Color color, const float strengthFrom, const float strengthTo) {
        const Vector3 along = Vector3Subtract(to, from);
        const Vector3 side = Vector3Normalize(Vector3CrossProduct(along, Vector3Subtract(view.camera.position, from)));
        const auto corner = [&](const Vector3 point, const float offset, const float v, const float strength) {
            const Color shade = Fade(color, std::clamp(strength, 0.0f, 1.0f));
            rlColor4ub(shade.r, shade.g, shade.b, shade.a);
            rlTexCoord2f(0.5f, v);
            rlVertex3f(point.x + side.x * offset, point.y + side.y * offset, point.z + side.z * offset);
        };
        rlSetTexture(view.assets.glow().id);
        rlBegin(RL_QUADS);
        corner(from, -widthFrom * 0.5f, 0.0f, strengthFrom);
        corner(from, widthFrom * 0.5f, 1.0f, strengthFrom);
        corner(to, widthTo * 0.5f, 1.0f, strengthTo);
        corner(to, -widthTo * 0.5f, 0.0f, strengthTo);
        rlEnd();
        rlSetTexture(0);
    }

    void DrawLightColumn(const FrameView &view, const Vector3 base, const float radiusLow, const float radiusHigh, const float height,
                           const Color color, const float strengthLow, const float strengthHigh) {
        constexpr int steps = 28;
        const float eye = std::atan2(view.camera.position.z - base.z, view.camera.position.x - base.x);
        const auto corner = [&](const int step, const bool high) {
            const float angle = static_cast<float>(step) * 2.0f * PI / steps;
            const float facing = std::abs(std::cos(angle - eye));
            const Color shade = Fade(color, std::clamp((high ? strengthHigh : strengthLow) * facing * facing, 0.0f, 1.0f));
            const Vector3 point = Vector3Add(base, Around(angle, high ? radiusHigh : radiusLow, high ? height : 0.0f));
            rlColor4ub(shade.r, shade.g, shade.b, shade.a);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_QUADS);
        for (int step = 0; step < steps; ++step) {
            corner(step, false);
            corner(step, true);
            corner(step + 1, true);
            corner(step + 1, false);
        }
        rlEnd();
    }

    void DrawSparkBurst(const FrameView &view, const Vector3 middle, const int count, const float reach, const float rise,
                          const float since, const float duration, const unsigned seed, const Color color, const Color pale) {
        if (since < 0.0f || since >= duration) {
            return;
        }
        for (int k = 0; k < count; ++k) {
            const float speed = 0.45f + 0.55f * world::hash01(k, 1, seed);
            const float life = since / (duration * (0.6f + 0.4f * world::hash01(k, 2, seed)));
            if (life >= 1.0f) {
                continue;
            }
            const float slow = 1.0f - (1.0f - life) * (1.0f - life);
            const Vector3 way = Around(static_cast<float>(k) * 2.39996f, reach * speed * slow,
                                       rise * (0.3f + 0.7f * world::hash01(k, 3, seed)) * slow - 0.9f * since * since);
            DrawGlow(view, Vector3Add(middle, way), 0.075f * (1.0f - 0.6f * life), k % 3 == 0 ? pale : color, 1.3f * (1.0f - life));
        }
    }

    void DrawShockRing(const FrameView &view, const Vector3 ground, const float reach, const float since, const float duration, const Color color,
                          const float strength) {
        if (since < 0.0f || since >= duration) {
            return;
        }
        const float life = since / duration;
        const float slow = 1.0f - (1.0f - life) * (1.0f - life);
        DrawGroundRing(view, ground, 0.15f + reach * slow, 0.05f + 0.16f * slow, Fade(color, std::clamp(strength * (1.0f - life) * (1.0f - life), 0.0f, 1.0f)));
    }

    void DrawDriftingDust(const FrameView &view, const Vector3 base, const int count, const float speed, const float low, const float high,
                         const float radiusLow, const float radiusHigh, const unsigned seed, const Color color, const Color pale, const float strength) {
        if (strength <= 0.01f) {
            return;
        }
        for (int k = 0; k < count; ++k) {
            const float turn = view.elapsed * speed * (0.7f + 0.6f * world::hash01(k, 1, seed)) + world::hash01(k, 2, seed);
            const float life = turn - std::floor(turn);
            const float angle = static_cast<float>(k) * 2.39996f + life * 3.5f;
            const float radius = Lerp(radiusLow, radiusHigh, life) * (0.7f + 0.3f * world::hash01(k, 3, seed));
            DrawGlow(view, Vector3Add(base, Around(angle, radius, Lerp(low, high, life))), 0.055f, k % 3 == 0 ? pale : color,
                     strength * 4.0f * life * (1.0f - life));
        }
    }
}
