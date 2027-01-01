#pragma once

#include <raylib.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"

import std;

namespace gui::world {
    class Fountain {
    public:
        static constexpr float Radius = 0.36f;

        Fountain() = default;
        Fountain(const Fountain &) = delete;
        Fountain &operator=(const Fountain &) = delete;
        ~Fountain() = default;

        void load(const std::function<void()> &loaded);

        void unload();

        void place(Vector3 position);

        void remove() { m_placed = false; }

        void draw(const render::Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const render::Lighting &lighting) const;

        void drawStreams(const Camera3D &camera, float time, float night) const;

        void collectLights(std::vector<render::PointLight> &lights, float time, float night) const;

    private:
        struct Basin {
            float level;
            float radius;
            float depth;
            float pillar;
            float lobes;
        };
        static const std::array<Basin, 3> Basins;

        [[nodiscard]] static Mesh makeDisc(const Basin &basin);

        [[nodiscard]] Vector3 toWorld(float radius, float angle, float height) const;

        assets::LoadedModel m_stone{};
        Model m_streams{};
        std::array<Mesh, 3> m_discs{};
        Texture2D m_mosaic{};
        Texture2D m_puff{};
        Material m_material{};

        Shader m_basinShader{};
        int m_basinTimeLoc{-1};
        int m_basinLoc{-1};
        int m_basinNumberLoc{-1};
        int m_basinTurnLoc{-1};
        Shader m_streamShader{};
        int m_streamTimeLoc{-1};
        int m_streamShadowLoc{-1};

        Matrix m_transform{};
        Vector3 m_position{};
        bool m_placed{false};
    };
}
