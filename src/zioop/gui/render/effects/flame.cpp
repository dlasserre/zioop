#include "zioop/gui/render/effects/flame.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    void DrawFlame(const FrameView &view, const Texture2D &film, const Vector3 foot, const Vector3 along,
                   const float width, const int seed, const float strength) {
        const Vector3 toEye = Vector3Subtract(view.camera.position, foot);
        const Vector3 side = Vector3Scale(Vector3Normalize(Vector3CrossProduct(along, toEye)), width * 0.5f);
        const Vector3 top = Vector3Add(foot, along);
        const bool mirrored = world::hash01(seed, 0, 829) < 0.5f;
        const float left = mirrored ? 1.0f : 0.0f;

        const auto corner = [](const Vector3 point, const float u, const float v) {
            rlTexCoord2f(u, v);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(film.id);
        rlBegin(RL_QUADS);
        rlColor4ub(static_cast<unsigned char>(world::hash01(seed, 1, 829) * 255.0f), 255,
                   static_cast<unsigned char>(std::clamp(strength, 0.0f, 1.0f) * 255.0f), 255);
        corner(Vector3Subtract(foot, side), left, 1.0f);
        corner(Vector3Add(foot, side), 1.0f - left, 1.0f);
        corner(Vector3Add(top, side), 1.0f - left, 0.0f);
        corner(Vector3Subtract(top, side), left, 0.0f);
        rlEnd();
        rlSetTexture(0);
    }
}
