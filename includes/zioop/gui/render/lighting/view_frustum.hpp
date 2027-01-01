#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    class ViewFrustum {
    public:
        void lookThrough(const Matrix &viewProjection);

        void lookThrough(const Camera3D &camera);

        [[nodiscard]] bool sees(Vector3 center, float radius) const;

        [[nodiscard]] bool sees(const BoundingBox &bounds, const Matrix &transform) const;

    private:
        std::array<Vector4, 4> m_sides{};
    };
}
