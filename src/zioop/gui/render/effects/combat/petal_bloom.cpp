#include "zioop/gui/render/effects/combat/petal_bloom.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"

import std;

namespace gui::render {
    namespace {
        void drawPetal(const std::vector<Vector3> &points, const std::vector<float> &widths, const float angle, const Color color) {
            constexpr std::array<float, 7> across{-1.0f, -0.93f, -0.82f, 0.0f, 0.82f, 0.93f, 1.0f};
            constexpr std::array<float, 7> light{0.0f, 1.0f, 0.34f, 0.16f, 0.34f, 1.0f, 0.0f};
            const Vector3 side = around(angle + 0.5f * PI, 0.5f, 0.0f), inside = around(angle, -0.12f, 0.05f);
            const auto corner = [&](const std::size_t i, const std::size_t k) {
                const Vector3 bend = Vector3Add(Vector3Scale(side, across[k]), Vector3Scale(inside, across[k] * across[k]));
                const Vector3 point = Vector3Add(points[i], Vector3Scale(bend, widths[i]));
                rlColor4ub(color.r, color.g, color.b, static_cast<unsigned char>(static_cast<float>(color.a) * light[k]));
                rlVertex3f(point.x, point.y, point.z);
            };
            rlBegin(RL_QUADS);
            for (std::size_t i = 0; i + 1 < points.size(); ++i) {
                for (std::size_t k = 0; k + 1 < across.size(); ++k) {
                    corner(i, k), corner(i, k + 1), corner(i + 1, k + 1), corner(i + 1, k);
                    corner(i + 1, k), corner(i + 1, k + 1), corner(i, k + 1), corner(i, k);
                }
            }
            rlEnd();
        }
    }

    void drawBloom(const FrameView &view, const Impact &impact, const bool light) {
        const float open = ramp(impact.age, 0.0f, 0.26f);
        const float shine = 1.0f - ramp(impact.age, 0.38f, 0.90f);
        if (shine <= 0.0f) {
            return;
        }
        const int petals = 5 + static_cast<int>(impact.level);
        const float size = impact.height * (0.62f + 0.12f * impact.level);
        constexpr int steps = 14;
        for (const bool inner: {false, true}) {
            const Color color = inner ? LanternGold : LanternPink;
            for (int k = 0; k < petals; ++k) {
                const float angle = (static_cast<float>(k) + (inner ? 0.5f : 0.0f)) * 2.0f * PI / static_cast<float>(petals) +
                                    impact.chance(0, 1567) * 6.0f + 0.5f * impact.age;
                std::vector<Vector3> points;
                std::vector<float> widths;
                for (int step = 0; step <= steps; ++step) {
                    const float t = static_cast<float>(step) / steps;
                    const float lean = (inner ? 0.62f : 1.0f) * open;
                    const float far = size * (0.18f + lean * 0.75f * std::pow(t, 0.8f));
                    const float up = size * (inner ? 1.0f : 0.72f) * (0.35f + 0.65f * open) * std::sin(t * (1.45f + 0.55f * lean));
                    points.push_back(Vector3Add(impact.feet, around(angle, far, 0.02f + up)));
                    widths.push_back(size * (inner ? 0.36f : 0.52f) * std::pow(std::sin(PI * std::pow(t, 0.75f)), 0.8f) * (0.4f + 0.6f * open));
                }
                drawPetal(points, widths, angle, light ? Fade(color, 0.85f * shine) : Fade(lookOf(impact.weapon).deep, 0.75f * shine));
                if (light) {
                    std::ranges::for_each(widths, [](float &width) { width *= 0.09f; });
                    drawBand(view, points, widths, Fade(color, 0.8f * shine));
                }
            }
        }
    }

    void drawPollen(const FrameView &view, const Impact &impact) {
        for (int k = 0; k < 16 + 12 * static_cast<int>(impact.level); ++k) {
            const float life = (impact.age - 0.03f - 0.25f * impact.chance(k, 1571)) / (0.6f + 0.6f * impact.chance(k, 1579));
            if (life <= 0.0f || life >= 1.0f) {
                continue;
            }
            const float angle = impact.chance(k, 1583) * 2.0f * PI + 1.6f * life;
            const float far = impact.height * (0.25f + (0.35f + 0.12f * impact.level) * std::sqrt(life) * (0.4f + impact.chance(k, 1597)));
            const float up = impact.height * (0.15f + 0.45f * impact.chance(k, 1601) + 0.95f * life);
            const Vector3 place = Vector3Add(impact.feet, around(angle, far, up));
            const float shine = std::min(life * 8.0f, 1.0f) * (1.0f - life);
            drawGlow(view, place, 0.050f, k % 3 == 2 ? LanternPink : LanternGold, 1.1f * shine);
            drawGlow(view, place, 0.018f, WHITE, 1.4f * shine);
        }
    }
}
