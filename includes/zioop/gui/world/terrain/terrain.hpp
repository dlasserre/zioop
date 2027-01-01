#pragma once

#include <raylib.h>

#include "zioop/gui/audio/sound_source.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/scene/agent_animation.hpp"
#include "zioop/gui/world/fountain.hpp"
#include "zioop/gui/world/grass.hpp"
#include "zioop/gui/world/island/island.hpp"
#include "zioop/gui/world/pond/pond.hpp"
#include "zioop/gui/world/terrain/flames.hpp"
#include "zioop/gui/world/terrain/ground.hpp"
#include "zioop/gui/world/terrain/scenery.hpp"

import std;

namespace gui::world {
    class Terrain {
    public:
        Terrain() = default;

        Terrain(const Terrain &) = delete;

        Terrain &operator=(const Terrain &) = delete;

        ~Terrain() = default;

        void loadProps(const std::function<void()> &loaded);

        void unload();

        bool ensure(std::size_t width, std::size_t height, Texture2D texture);

        [[nodiscard]] float heightAt(float x, float z) const { return m_ground.heightAt(x, z); }

        void draw(const render::Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const render::Lighting &lighting, float time) const;

        void drawGlow(const Camera3D &camera, float time, float night) const;

        void collectLights(std::vector<render::PointLight> &lights, float time, float night) const;

        [[nodiscard]] const Flames &flames() const { return m_flames; }

        [[nodiscard]] const Scenery &scenery() const { return m_scenery; }

        [[nodiscard]] std::vector<audio::SoundSource> soundSources() const;

        [[nodiscard]] std::optional<scene::Obstacle> obstacle() const;

    private:
        void buildGround();

        void furnish();

        void clear();

        Material m_material{};
        std::vector<Mesh> m_chunks;
        Grass m_grass;
        Pond m_pond;
        Island m_island;
        Fountain m_fountain;
        Ground m_ground{m_pond, m_island};
        Scenery m_scenery{m_ground};
        Flames m_flames;
    };
}
