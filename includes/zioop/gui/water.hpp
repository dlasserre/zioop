#pragma once

#include <raylib.h>

#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    // Something that has just touched the water: a flask that lands or that is taken away.
    struct Splash {
        Vector2 position{}; // In the units of the model of the spring.
        float age{};        // Seconds.
        float strength{};
    };

    // Moving water of the springs. The waves are computed by the graphics card, in water_waves.glsl.
    class Water {
    public:
        static constexpr std::size_t MaxSplashes = 4;

        // Places where the streams hit the basin, in the units of the model. Same values as in water_waves.glsl.
        static constexpr std::array<Vector2, 3> Impacts{{{0.107f, -0.600f}, {0.016f, -0.546f}, {0.199f, -0.568f}}};
        static constexpr float Level = 0.255f;
        static constexpr float Gravity = 5.3f;

        Water();

        ~Water();

        Water(const Water &) = delete;

        Water &operator=(const Water &) = delete;

        // Once per picture, before the first spring.
        void prepare(const Lighting &lighting, float time) const;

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
