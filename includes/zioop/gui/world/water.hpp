#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"

import std;

namespace gui::world {
    struct Splash {
        Vector2 position{};
        float age{};
        float strength{};
    };

    class Water {
    public:
        static constexpr std::size_t MaxSplashes = 4;

        static constexpr std::array<Vector2, 3> Impacts{{{0.107f, -0.600f}, {0.016f, -0.546f}, {0.199f, -0.568f}}};
        static constexpr float Level = 0.255f;
        static constexpr float Gravity = 5.3f;

        Water();

        ~Water();

        Water(const Water &) = delete;

        Water &operator=(const Water &) = delete;

        void prepare(const render::Lighting &lighting, float time) const;

        void draw(
            const Mesh &mesh,
            const Material &material,
            const Matrix &transform,
            float seed,
            float emissive,
            std::span<const Splash> splashes
        ) const;

    private:
        Shader m_shader{};
        int m_timeLoc{-1};
        int m_seedLoc{-1};
        int m_emissiveLoc{-1};
        int m_dropsLoc{-1};
    };
}
