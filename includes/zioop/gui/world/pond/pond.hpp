#pragma once

#include <raylib.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/pond/pond_basin.hpp"
#include "zioop/gui/world/pond/pond_dressing.hpp"
#include "zioop/gui/world/pond/pond_fish.hpp"
#include "zioop/gui/world/pond/pond_mesh.hpp"
#include "zioop/gui/world/pond/pond_water.hpp"

import std;

namespace gui::world {
    class Pond {
    public:
        Pond() = default;
        Pond(const Pond &) = delete;
        Pond &operator=(const Pond &) = delete;
        ~Pond() = default;

        void load(const std::function<void()> &loaded);

        void unload();

        void settle(std::size_t height, const PondBasin::Heights &natural) { m_basin.settle(height, natural); }

        void build(const PondBasin::Heights &ground, const std::vector<Vector3> &stream, const PondBasin::Heights &brook);

        void clear();

        [[nodiscard]] const PondBasin &basin() const { return m_basin; }

        [[nodiscard]] const std::vector<PondSpot> &surroundings() const { return m_dressing.surroundings; }

        void prepare(const render::Lighting &lighting, float time) const;

        void draw(const render::Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const render::Lighting &lighting, float time) const;

        void drawMist(const Camera3D &camera, float time, float night) const;

    private:
        void drawItem(const render::Lighting &lighting, const PlacedPondItem &placed, float distance) const;

        void drawFish(const render::Lighting &lighting, const PondFish &fish, float distance) const;

        std::array<assets::LoadedModel, static_cast<std::size_t>(PondItem::Count)> m_models{};
        Texture2D m_puff{};
        PondWater m_water;
        PondBasin m_basin;
        PondMeshes m_meshes;
        PondDressing m_dressing;
        bool m_ready{false};
    };
}
