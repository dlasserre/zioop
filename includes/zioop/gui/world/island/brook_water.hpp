#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/island/brook.hpp"

import std;

namespace gui::world {
    class BrookWater {
    public:
        BrookWater() = default;
        BrookWater(const BrookWater &) = delete;
        BrookWater &operator=(const BrookWater &) = delete;
        ~BrookWater() = default;

        void load();

        void unload();

        void build(const Brook &brook);

        void clear();

        void draw(const render::Lighting &lighting, float time) const;

        void drawMist(const Brook &brook, const Camera3D &camera, float time, float night) const;

    private:
        Mesh m_mesh{};
        Shader m_shader{};
        Material m_material{};
        Texture2D m_puff{};
    };
}
