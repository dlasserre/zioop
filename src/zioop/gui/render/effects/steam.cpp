#include "zioop/gui/render/effects/steam.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/palette.hpp"

import std;

namespace gui::render {
    void DrawSteam(const FrameView &view, const Vector3 position, const float size, const float strength, const float night) {
        const Vector3 color = Vector3Scale(Vector3Lerp({0.95f, 0.96f, 0.98f}, {0.36f, 0.40f, 0.48f}, night), strength);
        DrawBillboard(view.camera, view.assets.glow(), position, size, ColorFromNormalized({color.x, color.y, color.z, strength}));
    }

    void DrawHotSpark(const FrameView &view, const Vector3 position, const Vector3 speed, const float width,
                      const float strength, const bool light) {
        const float shine = std::clamp(strength, 0.0f, 1.0f);
        const Vector3 half = Vector3Scale(speed, 0.020f);
        const Vector3 side = Vector3Normalize(Vector3CrossProduct(half, Vector3Subtract(view.camera.position, position)));
        const auto streak = [&](const float size, const Color color) {
            const Vector3 across = Vector3Scale(side, width * size);
            const auto corner = [&](const float u, const float v) {
                const Vector3 point = Vector3Add(position, Vector3Add(Vector3Scale(half, u), Vector3Scale(across, v)));
                rlTexCoord2f(0.5f + 0.5f * u, 0.5f + 0.5f * v);
                rlVertex3f(point.x, point.y, point.z);
            };
            rlColor4ub(color.r, color.g, color.b, color.a);
            corner(-1.0f, -1.0f);
            corner(-1.0f, 1.0f);
            corner(1.0f, 1.0f);
            corner(1.0f, -1.0f);
        };
        rlSetTexture(view.assets.glow().id);
        rlBegin(RL_QUADS);
        if (light) {
            streak(1.0f, Fade(EMBER_ORANGE, shine));
            streak(0.5f, Fade(EMBER_WHITE, shine));
        } else {
            streak(1.1f, Fade(Color{235, 85, 10, 255}, shine));
        }
        rlEnd();
        rlSetTexture(0);
    }
}
