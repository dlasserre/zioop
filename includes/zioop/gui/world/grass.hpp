#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"

import std;

namespace gui::world {
    struct Blade {
        enum Kind : unsigned char { Leaf, SeedHead, Flower };

        Vector3 root{};
        float height{};
        float angle{};
        float bend{};
        float width{};
        float seed{};
        Vector2 slope{};
        Color tone{};
    };

    [[nodiscard]] Color shade(Vector3 color, float light);

    class Grass {
    public:
        static constexpr float HEIGHT = 0.21f;

        Grass() = default;
        Grass(const Grass &) = delete;
        Grass &operator=(const Grass &) = delete;
        ~Grass() = default;

        void load();

        void plant(std::span<const Blade> blades, Vector3 center, float radius);

        void draw(const render::Lighting &lighting, const Camera3D &camera, float time) const;

        void clear();

        void unload();

    private:
        struct Patch {
            Vector3 center;
            float radius;
            int blades;
            unsigned vertexArray;
            unsigned buffer;
        };

        std::vector<Patch> m_patches;
        Shader m_shader{};
        unsigned m_strip{0};
        int m_viewProjectionLoc{-1};
        int m_timeLoc{-1};
        int m_pixelLoc{-1};
        int m_segmentsLoc{-1};
        int m_thickeningLoc{-1};
    };
}
