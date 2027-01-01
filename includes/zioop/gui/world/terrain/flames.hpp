#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/terrain/ground.hpp"
#include "zioop/gui/world/terrain/scenery.hpp"

import std;

namespace gui::world {
    class Flames {
    public:
        struct Flame {
            Vector3 position;
            Vector3 foot;
            bool torch;
            float size;
            float lightRadius;
            float lightStrength;
        };

        Flames() = default;

        Flames(const Flames &) = delete;

        Flames &operator=(const Flames &) = delete;

        void load(const std::function<void()> &loaded);

        void clear() { m_flames.clear(); }

        void unload();

        void light(const Ground &ground, Scenery &scenery, Scenery::Kind kind, Vector3 position, float height, float angle);

        void begin(float time) const;

        void end() const;

        void draw(const Camera3D &camera, float time, float night) const;

        void collectLights(std::vector<render::PointLight> &lights, float time, float night) const;

        [[nodiscard]] bool empty() const { return m_glow.id == 0 || m_flames.empty(); }

        [[nodiscard]] const std::vector<Flame> &all() const { return m_flames; }

        [[nodiscard]] const Texture2D &torchFire() const { return m_torchFire; }

        [[nodiscard]] const Texture2D &campFire() const { return m_campFire; }

        [[nodiscard]] static float flicker(float time, float seed);

    private:
        void drawFires(const Camera3D &camera, float time) const;

        void drawHalos(const Camera3D &camera, float time, float night) const;

        std::vector<Flame> m_flames;
        Texture2D m_glow{};
        Texture2D m_torchFire{};
        Texture2D m_campFire{};
        Shader m_shader{};
        int m_timeLoc{-1};
    };
}
