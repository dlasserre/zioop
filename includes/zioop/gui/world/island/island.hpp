#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/island/brook.hpp"
#include "zioop/gui/world/island/brook_water.hpp"
#include "zioop/gui/world/island/island_outline.hpp"
#include "zioop/gui/world/island/islet.hpp"

import std;

namespace gui::world {
    class Island {
    public:
        using Heights = std::function<float(float, float)>;

        Island() = default;
        Island(const Island &) = delete;
        Island &operator=(const Island &) = delete;
        ~Island() = default;

        void load();

        void unload();

        void settle(std::size_t width, std::size_t height);

        void pour(const Vector2 from, const float level) { m_brook.pour(from, level, m_outline); }

        void build(const Heights &ground);

        void clear();

        [[nodiscard]] const IslandOutline &outline() const { return m_outline; }

        [[nodiscard]] const Brook &brook() const { return m_brook; }

        [[nodiscard]] const std::vector<Islet> &islets() const { return m_islets; }

        void draw(const render::Lighting &lighting) const;

        void drawWater(const render::Lighting &lighting, const float time) const { m_water.draw(lighting, time); }

        void drawMist(const Camera3D &camera, const float time, const float night) const { m_water.drawMist(m_brook, camera, time, night); }

    private:
        IslandOutline m_outline;
        Brook m_brook;
        BrookWater m_water;
        std::vector<Islet> m_islets;
        std::vector<Mesh> m_rocks;
        Texture2D m_stone{};
        Texture2D m_relief{};
        Shader m_shader{};
        Material m_material{};
    };
}
