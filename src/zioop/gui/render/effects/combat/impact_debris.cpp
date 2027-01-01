#include "zioop/gui/render/effects/combat/impact_debris.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"

import std;

namespace gui::render {
    namespace {
        void drawClod(const Vector3 middle, const float size, const float spin, const Color color) {
            const Vector3 right = Vector3Scale({std::cos(spin), 0.35f * std::sin(spin * 1.3f), std::sin(spin)}, size);
            const Vector3 front = Vector3Scale(Vector3Normalize(Vector3CrossProduct(right, {0.3f, 1.0f, 0.1f})), size * 0.75f);
            const Vector3 up = Vector3Scale(Vector3Normalize(Vector3CrossProduct(front, right)), size * 0.65f);
            rlBegin(RL_TRIANGLES);
            for (int face = 0; face < 8; ++face) {
                const std::array sides{(face & 1) != 0 ? 1.0f : -1.0f, (face & 2) != 0 ? 1.0f : -1.0f, (face & 4) != 0 ? 1.0f : -1.0f};
                const std::array offsets{Vector3Scale(right, sides[0]), Vector3Scale(up, sides[1]), Vector3Scale(front, sides[2])};
                const Vector3 out = Vector3Normalize(Vector3Add(Vector3Add(offsets[0], offsets[1]), offsets[2]));
                const float sun = std::max(0.0f, Vector3DotProduct(out, {0.45f, 0.80f, 0.40f}));
                const Color tone = ColorBrightness(color, -0.55f + 0.75f * sun);
                rlColor4ub(tone.r, tone.g, tone.b, tone.a);
                const bool turned = sides[0] * sides[1] * sides[2] < 0.0f;
                for (const std::size_t k: turned ? std::array<std::size_t, 3>{0, 2, 1} : std::array<std::size_t, 3>{0, 1, 2}) {
                    const Vector3 point = Vector3Add(middle, offsets[k]);
                    rlVertex3f(point.x, point.y, point.z);
                }
            }
            rlEnd();
        }
    }

    void drawImpactDust(const FrameView &view, const Impact &impact, const float night) {
        const int puffs = 34 + 14 * static_cast<int>(impact.level);
        for (int k = 0; k < puffs; ++k) {
            const float life = impact.age / (0.55f + 0.55f * impact.chance(k, 1201));
            if (life >= 1.0f) {
                continue;
            }
            const float angle = impact.chance(k, 1213) * 2.0f * PI;
            const float far = (0.08f + 0.05f * impact.level) + (0.12f + 0.05f * impact.level) * std::sqrt(life) * (0.5f + impact.chance(k, 1217));
            Vector3 place = Vector3Add(impact.feet, around(angle, far, 0.0f));
            place = Vector3Add(place, Vector3Scale(impact.direction, 0.05f * std::sqrt(life)));
            place.y = view.terrain.heightAt(place.x, place.z) + 0.025f + (0.05f + 0.08f * impact.chance(k, 1223)) * life;
            const float strength = 0.62f * std::min(life * 12.0f, 1.0f) * (1.0f - life) * (1.0f - life);
            const Vector3 tone = Vector3Scale(Vector3Lerp({0.86f, 0.73f, 0.55f}, {0.24f, 0.22f, 0.22f}, night),
                                              strength * (0.80f + 0.35f * impact.chance(k, 1229)));
            DrawBillboard(view.camera, view.assets.glow(), place, 0.05f + 0.13f * life,
                          ColorFromNormalized({std::min(tone.x, 1.0f), std::min(tone.y, 1.0f), std::min(tone.z, 1.0f), strength}));
        }
    }

    void drawImpactClods(const FrameView &view, const Impact &impact, const float night) {
        const float fade = 1.0f - ramp(impact.age, 0.75f, 1.05f);
        const int clods = 16 + 8 * static_cast<int>(impact.level);
        for (int k = 0; fade > 0.0f && k < clods; ++k) {
            const float angle = impact.chance(k, 1231) * 2.0f * PI;
            const float push = 0.35f + 0.55f * impact.chance(k, 1237);
            const float jump = 1.0f + 1.1f * impact.chance(k, 1249);
            Vector3 place = Vector3Add(impact.feet, around(angle, 0.12f + push * impact.age, 0.03f + jump * impact.age - 2.6f * impact.age * impact.age));
            const float ground = view.terrain.heightAt(place.x, place.z) + 0.008f;
            place.y = std::max(place.y, ground);
            const bool grass = impact.chance(k, 1259) < 0.35f;
            const float shade = -0.45f * night + 0.20f * (impact.chance(k, 1277) - 0.5f);
            const Color tone = Fade(ColorBrightness(grass ? Color{128, 178, 62, 255} : Color{150, 104, 64, 255}, shade), fade);
            const float spin = angle + (place.y > ground ? impact.age * (9.0f + 9.0f * impact.chance(k, 1279)) : 0.0f);
            const float size = 0.7f + 0.8f * impact.chance(k, 1283);
            if (grass) {
                drawFlake(place, 0.014f * size, spin, tone);
            } else {
                drawClod(place, 0.011f * size, spin, tone);
            }
        }
    }

    void drawSplinters(const FrameView &view, const Impact &impact) {
        const auto [right, up] = screenAxes(view);
        for (int k = 0; k < 10 + 5 * static_cast<int>(impact.level); ++k) {
            const float life = impact.age / (0.35f + 0.35f * impact.chance(k, 1301));
            if (life >= 1.0f) {
                continue;
            }
            const float angle = impact.chance(k, 1303) * 2.0f * PI;
            const float push = impact.height * (0.9f + 1.3f * impact.chance(k, 1307)) * impact.age;
            Vector3 place = Vector3Add(impact.heart, Vector3Add(Vector3Scale(right, std::cos(angle) * push), Vector3Scale(up, std::sin(angle) * push)));
            place = Vector3Add(place, Vector3Scale(impact.direction, push * 0.7f));
            place.y += 0.5f * impact.age - 2.2f * impact.age * impact.age;
            drawFlake(place, 0.012f * (1.0f - 0.6f * life), angle + impact.age * 14.0f, Fade(Color{190, 16, 20, 255}, 1.0f - life * life));
        }
    }
}
