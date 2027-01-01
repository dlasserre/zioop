#include "zioop/gui/render/effects/combat/impact_flash.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"

import std;

namespace gui::render {
    void DrawShock(const FrameView &view, const Impact &impact, const bool light) {
        const float wide = impact.age / 0.34f;
        if (wide >= 1.0f) {
            return;
        }
        const float radius = 0.10f + (0.20f + 0.04f * impact.level) * std::sqrt(wide);
        const auto [color, deep] = LookOf(impact.weapon);
        DrawGroundRing(view, impact.feet, radius, 0.075f * (1.0f - 0.6f * wide), Fade(light ? color : deep, 0.75f * (1.0f - wide)));
        if (light) {
            DrawGroundRing(view, impact.feet, radius, 0.022f, Fade(WHITE, 0.9f * (1.0f - wide)));
        }
    }

    void DrawFlash(const FrameView &view, const Impact &impact, const bool light) {
        const float shine = 1.0f - Ramp(impact.age, 0.02f, 0.17f);
        if (shine <= 0.0f) {
            return;
        }
        const auto [right, up] = ScreenAxes(view);
        const auto [color, deep] = LookOf(impact.weapon);
        const float size = impact.height * (0.26f + 0.05f * impact.level) * (0.6f + 0.4f * Ramp(impact.age, 0.0f, 0.05f));
        for (int k = 0; k < 6; ++k) {
            const float angle = PI * static_cast<float>(k) / 6.0f + 0.35f * impact.chance(k, 1289);
            const Vector3 way = Vector3Scale(Vector3Add(Vector3Scale(right, std::cos(angle)), Vector3Scale(up, std::sin(angle))),
                                             size * (0.55f + 0.75f * impact.chance(k, 1291)));
            const std::array points{Vector3Subtract(impact.heart, way), impact.heart, Vector3Add(impact.heart, way)};
            const float width = size * 0.20f * shine;
            DrawBand(view, points, std::array{0.0f, width, 0.0f}, Fade(light ? color : deep, light ? 1.0f : 0.7f));
            if (light) {
                DrawBand(view, points, std::array{0.0f, width * 0.45f, 0.0f}, WHITE);
            }
        }
        if (light) {
            DrawGlow(view, impact.heart, size * 1.3f, color, 0.55f * shine);
        }
    }

    void DrawSlashes(const FrameView &view, const Impact &impact, const bool light) {
        const float drawn = Ramp(impact.age, -0.03f, 0.09f);
        const float shine = 1.0f - Ramp(impact.age, 0.12f, 0.34f);
        if (shine <= 0.0f) {
            return;
        }
        const auto [right, up] = ScreenAxes(view);
        const auto [color, deep] = LookOf(impact.weapon);
        const float side = impact.chance(0, 1297) < 0.5f ? -1.0f : 1.0f;
        const float size = impact.height * (0.33f + 0.05f * impact.level);
        const Vector3 middle = Vector3Add(impact.heart, Vector3Scale(impact.direction, impact.height * 0.24f));
        constexpr int steps = 18;
        for (int claw = 0; claw < 3; ++claw) {
            const float away = static_cast<float>(claw) - 1.0f;
            std::vector<Vector3> points;
            std::vector<float> widths;
            for (int k = 0; k <= steps; ++k) {
                const float t = static_cast<float>(k) / steps * drawn;
                const float along = 1.0f - 2.0f * t;
                const float x = side * (along * 0.62f + away * 0.26f);
                const float y = along * 0.80f - away * 0.13f;
                const float bend = side * 0.38f * (0.66f - along * along);
                points.push_back(Vector3Add(middle, Vector3Add(Vector3Scale(right, size * (x + bend)), Vector3Scale(up, size * y))));
                const float part = static_cast<float>(k) / steps;
                widths.push_back(size * 0.24f * std::pow(std::sin(PI * std::pow(part, 1.6f)), 0.8f) * shine * (1.0f - 0.22f * std::abs(away)));
            }
            DrawBand(view, points, widths, Fade(light ? color : deep, light ? shine : 0.85f * shine));
            if (light) {
                std::ranges::for_each(widths, [](float &width) { width *= 0.42f; });
                DrawBand(view, points, widths, Fade(Color{255, 240, 225, 255}, shine));
            }
        }
    }
}
