#pragma once

#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/render/creature.hpp"
#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/scene/history.hpp"
#include "zioop/gui/scene/scene_state.hpp"
#include "zioop/gui/scene/snapshot.hpp"
#include "zioop/gui/world/ambience.hpp"
#include "zioop/gui/world/day_cycle.hpp"
#include "zioop/gui/world/terrain/terrain.hpp"
#include "zioop/gui/world/trails/trails.hpp"
#include "zioop/gui/world/water.hpp"

import std;

namespace gui::app {
    class WorldView {
    public:
        explicit WorldView(const std::function<void()> &loaded);

        WorldView(const WorldView &) = delete;

        WorldView &operator=(const WorldView &) = delete;

        ~WorldView();

        [[nodiscard]] render::FrameView frame(const Camera3D &camera, const scene::MatrixSnapshot &snapshot,
                                              const scene::SceneState &scene, std::optional<std::size_t> selected) const;

        void settle(const scene::MatrixSnapshot &snapshot);

        void advance(float deltaTime);

        void prepare(float deltaTime, const render::FrameView &view);

        void draw(const render::FrameView &view, std::span<const scene::ActionView> path, Color pathColor);

        [[nodiscard]] const assets::AssetLibrary &assets() const { return m_assets; }

        [[nodiscard]] const world::Terrain &terrain() const { return m_terrain; }

        [[nodiscard]] world::DayCycle &dayCycle() { return m_dayCycle; }

    private:
        void placeLights(const render::FrameView &view);

        void drawShadows(const render::FrameView &view, float night);

        void drawSolids(const render::FrameView &view, float night);

        void drawGlow(const render::FrameView &view, float night);

        std::unique_ptr<render::Lighting> m_lighting;
        std::unique_ptr<world::Water> m_water;
        std::unique_ptr<render::CreatureShader> m_creatures;
        assets::AssetLibrary m_assets;
        world::Terrain m_terrain;
        world::Ambience m_ambience;
        world::Trails m_trails;
        world::DayCycle m_dayCycle{};
        float m_elapsed{0.0f};
    };
}
