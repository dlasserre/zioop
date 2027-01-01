#include "zioop/gui/render/lighting/view_frustum.hpp"

#include <raymath.h>

import std;

namespace gui::render {
    void ViewFrustum::lookThrough(const Matrix &viewProjection) {
        const Matrix &m = viewProjection;
        const Vector4 x{m.m0, m.m4, m.m8, m.m12};
        const Vector4 y{m.m1, m.m5, m.m9, m.m13};
        const Vector4 w{m.m3, m.m7, m.m11, m.m15};
        m_sides = {Vector4Add(w, x), Vector4Subtract(w, x), Vector4Add(w, y), Vector4Subtract(w, y)};
        for (Vector4 &side: m_sides) {
            side = Vector4Scale(side, 1.0f / std::max(Vector3Length({side.x, side.y, side.z}), 0.000001f));
        }
    }

    void ViewFrustum::lookThrough(const Camera3D &camera) {
        const float aspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(1, GetScreenHeight()));
        lookThrough(MatrixMultiply(GetCameraMatrix(camera), MatrixPerspective(camera.fovy * DEG2RAD, aspect, 0.01, 1000.0)));
    }

    bool ViewFrustum::sees(const Vector3 center, const float radius) const {
        return std::ranges::all_of(m_sides, [&](const Vector4 &side) {
            return side.x * center.x + side.y * center.y + side.z * center.z + side.w > -radius;
        });
    }

    bool ViewFrustum::sees(const BoundingBox &bounds, const Matrix &transform) const {
        const Vector3 center = Vector3Transform(Vector3Lerp(bounds.min, bounds.max, 0.5f), transform);
        const float scale = Vector3Length({transform.m0, transform.m1, transform.m2});
        constexpr float margin = 0.05f;
        return sees(center, Vector3Distance(bounds.min, bounds.max) * 0.5f * scale + margin);
    }
}
