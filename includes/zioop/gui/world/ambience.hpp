#pragma once

#include <raylib.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/terrain/terrain.hpp"

import std;

namespace gui::world {
    class Ambience {
    public:
        Ambience() = default;
        Ambience(const Ambience &) = delete;
        Ambience &operator=(const Ambience &) = delete;
        ~Ambience() = default;

        void load();

        void unload();

        void settle(const Terrain &terrain, std::size_t width, std::size_t height);

        void update(float time, float night);

        void collectLights(std::vector<render::PointLight> &lights) const;

        void prepare(render::Lighting &lighting) const;

        void draw(const render::Lighting &lighting, const Camera3D &camera) const;

        void drawGlow(const Camera3D &camera, Texture2D glow) const;

    private:
        struct Mote {
            Vector3 home;
            float seed;
            float size;
            bool magic;
        };

        struct Cloud {
            Vector3 middle;
            std::size_t breed;
        };

        struct Butterfly {
            std::size_t cloud;
            float seed;
        };

        [[nodiscard]] float roll(float from, float to);

        [[nodiscard]] Vector3 placeOf(const Butterfly &butterfly, float time) const;

        std::vector<assets::LoadedModel> m_breeds;
        std::vector<Mote> m_motes;
        std::vector<Cloud> m_clouds;
        std::vector<Butterfly> m_butterflies;
        Vector2 m_zone{};
        float m_zoneRadius{0.0f};
        float m_time{0.0f};
        float m_night{0.0f};
        std::mt19937 m_random{2024};
    };
}
