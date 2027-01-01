#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    class ShadowMap {
    public:
        static constexpr int Resolution = 4096;

        ShadowMap();

        ShadowMap(const ShadowMap &) = delete;

        ShadowMap &operator=(const ShadowMap &) = delete;

        ~ShadowMap();

        void begin(Vector3 center, float radius, Vector3 lightDirection);

        static void end();

        [[nodiscard]] unsigned int depth() const { return m_target.depth.id; }

        [[nodiscard]] const Matrix &viewProjection() const { return m_viewProjection; }

    private:
        RenderTexture2D m_target{};
        Matrix m_viewProjection{};
    };
}
