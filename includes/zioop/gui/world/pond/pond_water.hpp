#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/pond/pond_basin.hpp"

import std;

namespace gui::world {
    class PondWater {
    public:
        PondWater() = default;
        PondWater(const PondWater &) = delete;
        PondWater &operator=(const PondWater &) = delete;
        ~PondWater() = default;

        void load(const std::function<void()> &loaded);

        void unload();

        void drawBed(const render::Lighting &lighting, std::span<const Mesh> meshes) const;

        void drawSurface(const render::Lighting &lighting, std::span<const Mesh> meshes, Vector2 origin, float time) const;

        void drawFall(const render::Lighting &lighting, const Matrix &transform, float time) const;

    private:
        void copyScene() const;

        Model m_fall{};
        Texture2D m_pebbles{};
        Material m_material{};
        Shader m_waterShader{};
        Shader m_fallShader{};
        int m_waterTimeLoc{-1};
        int m_waterFrameLoc{-1};
        int m_waterImpactsLoc{-1};
        int m_fallTimeLoc{-1};
        mutable RenderTexture2D m_scene{};
    };
}
