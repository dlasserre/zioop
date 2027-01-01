#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/trails/trail_step.hpp"

import std;

namespace gui::world {
    class TrailMap {
    public:
        TrailMap() = default;
        TrailMap(const TrailMap &) = delete;
        TrailMap &operator=(const TrailMap &) = delete;
        ~TrailMap() = default;

        void load();

        void unload();

        void settle(std::size_t width, std::size_t height);

        void paint(std::span<const TrailStep> steps, render::Lighting &lighting, float time) const;

    private:
        void stamp(const Texture2D &brush, const TrailStep &step, Vector2 size, Color paint) const;

        void stampFire(const TrailStep &step, float start, float healed, float spread) const;

        void stampEarth(const TrailStep &step, float start, float healed, float spread) const;

        void stampStorm(const TrailStep &step, float start, float spread) const;

        void stampLight(const TrailStep &step, float spread) const;

        RenderTexture2D m_map{};
        Vector2 m_corner{};
        Vector2 m_size{};
        Texture2D m_foot{};
        Texture2D m_furrow{};
        Texture2D m_ring{};
    };
}
