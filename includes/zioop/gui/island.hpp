#pragma once

#include <raylib.h>

#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    // The floating rock that carries the arena, and the small islands around it.
    class Island {
    public:
        using Heights = std::function<float(float, float)>;

        struct Islet {
            Vector3 position; // Middle of its top.
            float radius;
            unsigned seed;
        };

        Island() = default;
        Island(const Island &) = delete;
        Island &operator=(const Island &) = delete;
        ~Island() = default;

        void load();

        void unload();

        // Draws the outline of the island around a board.
        void settle(std::size_t width, std::size_t height);

        // Traces the brook from the pond to the edge.
        void pour(Vector2 from, float level);

        // The bed of the brook dug in the ground.
        [[nodiscard]] float shape(float x, float z, float natural) const;

        // Distance to the middle of the brook.
        [[nodiscard]] float brook(float x, float z) const { return streamAt(x, z).distance; }

        [[nodiscard]] const std::vector<Vector3> &stream() const { return m_stream; } // Points of its surface.

        // From the middle of the board to the edge.
        [[nodiscard]] float reach(float angle) const;

        // Distance to the edge: negative in the void.
        [[nodiscard]] float inside(float x, float z) const;

        // The same point, brought back on the edge when it is in the void.
        [[nodiscard]] Vector2 hold(float x, float z) const;

        void build(const Heights &ground);

        void clear();

        void draw(const Lighting &lighting) const;

        void drawWater(const Lighting &lighting, float time) const;

        void drawMist(const Camera3D &camera, float time, float night) const;

        [[nodiscard]] const std::vector<Islet> &islets() const { return m_islets; }

        // Height of the top of a small island, "x" and "z" from its middle.
        [[nodiscard]] static float topOf(const Islet &islet, float x, float z);

        [[nodiscard]] static float edgeOf(const Islet &islet, float angle);

    private:
        struct Near {
            float distance;
            float level;
            float along; // Length since the pond.
        };

        [[nodiscard]] Near streamAt(float x, float z) const;

        void buildWater();

        // A hanging rock under an outline.
        void hang(Vector3 middle, float depth, int columns, int rows, unsigned seed,
                  const std::function<float(float)> &outline, const Heights &top);

        Vector2 m_middle{};
        std::vector<float> m_reach;
        std::vector<Islet> m_islets;
        std::vector<Mesh> m_rocks;
        std::vector<Vector3> m_stream;
        struct {
            Vector2 min, max;
        } m_banks{}; // Box around the brook.
        Vector2 m_out{}; // Direction of the water when it leaves the island.
        Mesh m_water{};
        Shader m_waterShader{};
        Texture2D m_puff{};
        Texture2D m_stone{};
        Texture2D m_relief{};
        Shader m_shader{};
        Material m_material{};
    };
}
