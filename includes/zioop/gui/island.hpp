#pragma once

#include <raylib.h>

#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    class Island {
    public:
        using Heights = std::function<float(float, float)>;

        struct Islet {
            Vector3 position;
            float radius;
            unsigned seed;
        };

        Island() = default;
        Island(const Island &) = delete;
        Island &operator=(const Island &) = delete;
        ~Island() = default;

        void load();

        void unload();

        void settle(std::size_t width, std::size_t height);

        void pour(Vector2 from, float level);

        [[nodiscard]] float shape(float x, float z, float natural) const;

        [[nodiscard]] float brook(float x, float z) const { return streamAt(x, z).distance; }

        [[nodiscard]] const std::vector<Vector3> &stream() const { return m_stream; }

        [[nodiscard]] float reach(float angle) const;

        [[nodiscard]] float inside(float x, float z) const;

        [[nodiscard]] Vector2 hold(float x, float z) const;

        void build(const Heights &ground);

        void clear();

        void draw(const Lighting &lighting) const;

        void drawWater(const Lighting &lighting, float time) const;

        void drawMist(const Camera3D &camera, float time, float night) const;

        [[nodiscard]] const std::vector<Islet> &islets() const { return m_islets; }

        [[nodiscard]] static float topOf(const Islet &islet, float x, float z);

        [[nodiscard]] static float edgeOf(const Islet &islet, float angle);

    private:
        struct Near {
            float distance;
            float level;
            float along;
        };

        [[nodiscard]] Near streamAt(float x, float z) const;

        void buildWater();

        void hang(Vector3 middle, float depth, int columns, int rows, unsigned seed,
                  const std::function<float(float)> &outline, const Heights &top);

        Vector2 m_middle{};
        std::vector<float> m_reach;
        std::vector<Islet> m_islets;
        std::vector<Mesh> m_rocks;
        std::vector<Vector3> m_stream;
        struct {
            Vector2 min, max;
        } m_banks{};
        Vector2 m_out{};
        Mesh m_water{};
        Shader m_waterShader{};
        Texture2D m_puff{};
        Texture2D m_stone{};
        Texture2D m_relief{};
        Shader m_shader{};
        Material m_material{};
    };
}
