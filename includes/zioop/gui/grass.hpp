#pragma once

#include <raylib.h>

#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    // What the graphics card needs to draw one blade. Its curve and its movement are computed in grass.vs.
    struct Blade {
        enum Kind : unsigned char { Leaf, SeedHead, Flower };

        Vector3 root{};
        float height{};
        float angle{};   // Direction in which the blade leans.
        float bend{};    // How far it leans, relative to its height.
        float width{};   // Half of its width, or the radius of a flower.
        float seed{};    // Random number that makes each blade move and look different.
        Vector2 slope{}; // Horizontal part of the ground normal.
        Color tone{};    // The alpha channel holds the kind.
    };

    // Draws a meadow: every blade is one small copy ("instance") of the same strip of triangles.
    class Grass {
    public:
        Grass() = default;
        Grass(const Grass &) = delete;
        Grass &operator=(const Grass &) = delete;
        ~Grass() = default;

        void load();

        // Blades must come in random order: far away, only the first ones of each patch are drawn.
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
