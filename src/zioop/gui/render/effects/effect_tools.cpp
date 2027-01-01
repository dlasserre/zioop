#include "zioop/gui/render/effects/effect_tools.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/placement.hpp"

import std;


namespace gui::render {
    float ramp(const float value, const float from, const float to) {
        const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    float wave(const float value, const float start, const float full, const float fade, const float end) {
        return ramp(value, start, full) * (1.0f - ramp(value, fade, end));
    }

    Vector3 around(const float angle, const float radius, const float height) {
        return {std::cos(angle) * radius, height, std::sin(angle) * radius};
    }

    float attackTime(const scene::AgentMotion &motion) {
        const bool attacking = motion.animation >= 0 && motion.animation == motion.body->attackAnimation;
        return attacking ? static_cast<float>(motion.frame) / 60.0f + motion.animationTimer : -1.0f;
    }

    std::vector<Vector3> bonePlaces(const FrameView &view, const scene::AgentMotion &motion, const Vector3 feet) {
        const auto &body = *motion.body;
        view.creatures.setPose(body, FrameView::agentPose(motion));
        const Vector3 place = Vector3Add(feet, {0.0f, body.baseY * motion.growth, 0.0f});
        const Matrix world = MatrixMultiply(body.model.transform,
                                            placementTransform(place, motion.facing, body.scale * motion.growth));
        std::vector<Vector3> points;
        for (int bone = 0; bone < body.model.boneCount; ++bone) {
            const Vector3 rest = body.model.bindPose[bone].translation;
            points.push_back(Vector3Transform(Vector3Transform(rest, body.model.meshes[0].boneMatrices[bone]), world));
        }
        return points;
    }

    void drawGlow(const FrameView &view, const Vector3 position, const float size, const Color color, const float strength) {
        DrawBillboard(view.camera, view.assets.glow(), position, size, Fade(color, std::clamp(strength, 0.0f, 1.0f)));
    }

    void drawFlake(const Vector3 middle, const float size, const float spin, const Color color) {
        const Vector3 across = Vector3Scale({std::cos(spin), std::sin(spin * 1.7f) * 0.6f, std::sin(spin)}, size);
        const Vector3 along = Vector3Scale({-std::sin(spin * 0.6f), std::cos(spin * 1.3f), 0.5f * std::cos(spin)}, size * 0.7f);
        const auto corner = [&](const Vector3 offset) {
            rlVertex3f(middle.x + offset.x, middle.y + offset.y, middle.z + offset.z);
        };
        rlBegin(RL_QUADS);
        rlColor4ub(color.r, color.g, color.b, color.a);
        corner(across);
        corner(along);
        corner(Vector3Negate(across));
        corner(Vector3Negate(along));
        corner(Vector3Negate(along));
        corner(Vector3Negate(across));
        corner(along);
        corner(across);
        rlEnd();
    }

    void drawBand(const FrameView &view, const std::span<const Vector3> points, const std::span<const float> widths,
                  const Color color) {
        const auto side = [&](const std::size_t i) {
            const Vector3 along = Vector3Subtract(points[std::min(i + 1, points.size() - 1)], points[i > 0 ? i - 1 : 0]);
            const Vector3 toEye = Vector3Subtract(view.camera.position, points[i]);
            return Vector3Scale(Vector3Normalize(Vector3CrossProduct(along, toEye)), widths[i] * 0.5f);
        };
        const auto corner = [](const Vector3 point, const float v) {
            rlTexCoord2f(0.5f, v);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(view.assets.glow().id);
        rlBegin(RL_QUADS);
        rlColor4ub(color.r, color.g, color.b, color.a);
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            if (widths[i] <= 0.0f && widths[i + 1] <= 0.0f) {
                continue;
            }
            const Vector3 first = side(i), second = side(i + 1);
            corner(Vector3Subtract(points[i], first), 0.0f);
            corner(Vector3Add(points[i], first), 1.0f);
            corner(Vector3Add(points[i + 1], second), 1.0f);
            corner(Vector3Subtract(points[i + 1], second), 0.0f);
        }
        rlEnd();
        rlSetTexture(0);
    }

    void drawGroundRing(const FrameView &view, const Vector3 center, const float radius, const float width, const Color color) {
        constexpr int steps = 48;
        const auto corner = [&](const int step, const float r, const float v) {
            Vector3 point = Vector3Add(center, around(static_cast<float>(step) * 2.0f * PI / steps, r, 0.0f));
            point.y = view.terrain.heightAt(point.x, point.z) + 0.025f;
            rlTexCoord2f(0.5f, v);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(view.assets.glow().id);
        rlBegin(RL_QUADS);
        rlColor4ub(color.r, color.g, color.b, color.a);
        for (int k = 0; k < steps; ++k) {
            corner(k, radius - width * 0.5f, 0.0f);
            corner(k + 1, radius - width * 0.5f, 0.0f);
            corner(k + 1, radius + width * 0.5f, 1.0f);
            corner(k, radius + width * 0.5f, 1.0f);
        }
        rlEnd();
        rlSetTexture(0);
    }
}
