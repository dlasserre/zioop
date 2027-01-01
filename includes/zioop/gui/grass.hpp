#pragma once

#include <raylib.h>

#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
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

    class Grass {
    public:
        Grass() = default;
        Grass(const Grass &) = delete;
        Grass &operator=(const Grass &) = delete;
        ~Grass() = default;

        void load();

        void plant(std::span<const Blade> blades, Vector3 center, float radius);

        void draw(const Lighting &lighting, const Camera3D &camera, float time) const;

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
