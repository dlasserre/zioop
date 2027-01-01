#include "zioop/gui/render/effects/combat/reinforcement.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        void drawGroundLine(const FrameView &view, const Vector3 from, const Vector3 to, const float width, const Color color) {
            const Vector3 side = Vector3Scale(Vector3Normalize({to.z - from.z, 0.0f, from.x - to.x}), width * 0.5f);
            constexpr int steps = 6;
            const auto corner = [&](const int step, const float way) {
                Vector3 point = Vector3Add(Vector3Lerp(from, to, static_cast<float>(step) / steps), Vector3Scale(side, way));
                point.y = view.terrain.heightAt(point.x, point.z) + 0.027f;
                rlTexCoord2f(0.5f, 0.5f + 0.5f * way);
                rlVertex3f(point.x, point.y, point.z);
            };
            rlSetTexture(view.assets.glow().id);
            rlBegin(RL_QUADS);
            rlColor4ub(color.r, color.g, color.b, color.a);
            for (int k = 0; k < steps; ++k) {
                corner(k, -1.0f);
                corner(k + 1, -1.0f);
                corner(k + 1, 1.0f);
                corner(k, 1.0f);
            }
            rlEnd();
            rlSetTexture(0);
        }

        void drawCircle(const FrameView &view, const Vector3 feet, const float radius, const float turn, const float shine, const Color color) {
            if (shine <= 0.0f) {
                return;
            }
            const Color bright = Fade(color, shine);
            const Color white = Fade(ColorBrightness(color, 0.75f), shine);
            for (const float ring: {1.0f, 0.74f}) {
                DrawGroundRing(view, feet, radius * ring, 0.050f, bright);
                DrawGroundRing(view, feet, radius * ring, 0.016f, white);
            }
            const auto at = [&](const float angle, const float far) { return Vector3Add(feet, Around(angle, radius * far, 0.0f)); };
            constexpr int tips = 5;
            for (int k = 0; k < tips; ++k) {
                const float angle = turn + static_cast<float>(k) * 2.0f * PI / tips;
                const float other = angle + 4.0f * PI / tips;
                drawGroundLine(view, at(angle, 0.74f), at(other, 0.74f), 0.040f, bright);
                drawGroundLine(view, at(angle, 0.74f), at(other, 0.74f), 0.013f, white);
            }
            constexpr int signs = 12;
            for (int k = 0; k < signs; ++k) {
                const float angle = -0.6f * turn + static_cast<float>(k) * 2.0f * PI / signs;
                for (int stroke = 0; stroke < 3; ++stroke) {
                    const auto corner = [&](const unsigned number) {
                        return at(angle + (world::hash01(k, stroke, number) - 0.5f) * 0.26f, 0.80f + 0.14f * world::hash01(k, stroke, number + 1));
                    };
                    drawGroundLine(view, corner(1433), corner(1439), 0.018f, white);
                }
            }
        }

        void drawComet(const FrameView &view, const Vector3 from, const Vector3 to, const float flight, const Color color, const bool light) {
            constexpr int steps = 26;
            const float high = 0.45f + 0.16f * Vector3Distance(from, to);
            const auto at = [&](const float part) {
                Vector3 point = Vector3Lerp(from, to, part);
                point.y += high * 4.0f * part * (1.0f - part);
                return point;
            };
            const float head = std::min(flight, 1.0f), tail = std::max(0.0f, flight - 0.42f);
            if (tail >= 1.0f || flight <= 0.0f) {
                return;
            }
            std::vector<Vector3> points;
            std::vector<float> widths;
            for (int k = 0; k <= steps; ++k) {
                const float part = static_cast<float>(k) / steps;
                points.push_back(at(tail + (head - tail) * part));
                widths.push_back(0.085f * part * std::sqrt(part));
            }
            DrawBand(view, points, widths, light ? color : Fade(ColorBrightness(color, -0.35f), 0.75f));
            if (!light) {
                return;
            }
            std::ranges::for_each(widths, [](float &width) { width *= 0.40f; });
            DrawBand(view, points, widths, ColorBrightness(color, 0.8f));
            if (flight < 1.0f) {
                DrawGlow(view, points.back(), 0.26f, color, 0.9f);
                DrawGlow(view, points.back(), 0.09f, WHITE, 1.0f);
            }
            for (int k = 0; k < 40; ++k) {
                const float leave = world::hash01(k, 3, 1447);
                const float life = (flight - leave) / 0.7f;
                if (life > 0.0f && life < 1.0f) {
                    Vector3 point = Vector3Add(at(leave), Around(world::hash01(k, 5, 1451) * 2.0f * PI, 0.10f * life, 0.0f));
                    point.y -= 0.22f * life * life;
                    DrawGlow(view, point, 0.026f, color, 1.4f * (1.0f - life));
                }
            }
        }
    }

    void DrawCall(const FrameView &view, const scene::Call &call, const bool light) {
        const auto &caller = view.scene.motions().at(call.callerId);
        const auto &born = view.scene.motions().at(call.bornId);
        const auto onGround = [&](const Vector3 place) { return Vector3{place.x, view.terrain.heightAt(place.x, place.z), place.z}; };
        const Vector3 feet = onGround(caller.current), end = onGround(born.current);
        const float height = caller.body->height * caller.growth;
        const Color team = TeamColor(call.teamId);
        const Color color = light ? ColorBrightness(team, 0.15f) : ColorBrightness(team, -0.25f);
        const float shine = light ? 1.0f : 0.65f;

        const float open = Ramp(call.age, 0.0f, 0.30f);
        drawCircle(view, feet, (0.20f + height * 0.32f) * (0.5f + 0.5f * open), call.age * 1.5f,
                   shine * open * (1.0f - Ramp(call.age, 0.95f, 1.6f)), color);
        const Vector3 top = Vector3Add(feet, {0.0f, height * 1.25f, 0.0f});
        if (light) {
            const float ready = Wave(call.age, 0.05f, scene::Call::Leave - 0.02f, scene::Call::Leave, scene::Call::Leave + 0.10f);
            DrawGlow(view, top, 0.30f * ready, color, ready);
            DrawGlow(view, top, 0.10f * ready, WHITE, ready);
            for (int k = 0; k < 18; ++k) {
                const float life = (call.age - 0.25f * world::hash01(k, 9, 1453)) / 0.32f;
                if (life > 0.0f && life < 1.0f) {
                    const float angle = static_cast<float>(k) * 2.4f + 3.0f * life;
                    const Vector3 start = Vector3Add(feet, Around(angle, 0.20f + height * 0.3f, 0.02f));
                    DrawGlow(view, Vector3Lerp(start, top, life * life), 0.030f, color, 1.5f * life);
                }
            }
        }
        drawComet(view, top, Vector3Add(end, {0.0f, 0.03f, 0.0f}),
                  (call.age - scene::Call::Leave) / (scene::Call::Land - scene::Call::Leave), color, light);
        const float landed = (call.age - scene::Call::Land) / 0.55f;
        if (landed > 0.0f && landed < 1.0f) {
            DrawGroundRing(view, end, 0.08f + 0.42f * std::sqrt(landed), 0.055f, Fade(color, shine * (1.0f - landed)));
        }
        drawCircle(view, end, 0.26f, -call.age * 1.5f, shine * Wave(call.age, scene::Call::Land, scene::Call::Land + 0.12f, 1.75f, 2.2f), color);
    }
}
