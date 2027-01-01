#include "zioop/gui/app/world_view.hpp"

#include "zioop/gui/render/agent_renderer.hpp"
#include "zioop/gui/render/effects/agent_lights.hpp"
#include "zioop/gui/render/effects/combat_effects.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/history_trail.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/level_aura.hpp"
#include "zioop/gui/render/effects/life_effects.hpp"
#include "zioop/gui/render/effects/look_beam.hpp"
#include "zioop/gui/render/effects/ritual_effect.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"
#include "zioop/gui/render/harvest/gift_flights.hpp"
#include "zioop/gui/render/harvest/harvest_glow.hpp"
#include "zioop/gui/render/harvest/resources.hpp"
#include "zioop/gui/render/mystery/mystery_boxes.hpp"
#include "zioop/gui/render/mystery/mystery_glow.hpp"

import std;

namespace gui::app {
    namespace {
        assets::AssetLibrary loadAssets(const std::function<void()> &loaded) {
            auto assets = assets::AssetLibrary::load(loaded);
            if (!assets) {
                throw std::runtime_error(assets.error().message);
            }
            return std::move(*assets);
        }

        void drawBodies(const render::FrameView &view, const float night) {
            render::DrawAgents(view);
            render::DrawMysteryBoxes(view);
            render::DrawResources(view, night);
        }
    }

    WorldView::WorldView(const std::function<void()> &loaded)
        : m_lighting(std::make_unique<render::Lighting>()),
          m_water(std::make_unique<world::Water>()),
          m_creatures(std::make_unique<render::CreatureShader>()),
          m_assets(loadAssets(loaded)) {
        m_terrain.loadProps(loaded);
        m_ambience.load();
        m_trails.load();
    }

    WorldView::~WorldView() {
        m_trails.unload();
        m_ambience.unload();
        m_terrain.unload();
    }

    render::FrameView WorldView::frame(const Camera3D &camera, const scene::MatrixSnapshot &snapshot,
                                       const scene::SceneState &scene, const std::optional<std::size_t> selected) const {
        return {
            .camera = camera,
            .snapshot = snapshot,
            .scene = scene,
            .assets = m_assets,
            .terrain = m_terrain,
            .lighting = *m_lighting,
            .water = *m_water,
            .creatures = *m_creatures,
            .elapsed = m_elapsed,
            .selected = selected
        };
    }

    void WorldView::settle(const scene::MatrixSnapshot &snapshot) {
        if (m_terrain.ensure(snapshot.width, snapshot.height, m_assets.ground())) {
            m_ambience.settle(m_terrain, snapshot.width, snapshot.height);
            m_trails.settle(snapshot.width, snapshot.height);
        }
    }

    void WorldView::advance(const float deltaTime) {
        m_elapsed += deltaTime;
        m_dayCycle.update(deltaTime);
    }

    void WorldView::prepare(const float deltaTime, const render::FrameView &view) {
        m_ambience.update(view.elapsed, m_dayCycle.environment().night);
        m_ambience.prepare(*m_lighting);
        m_trails.update(deltaTime, view);
        m_trails.paint(*m_lighting, view.elapsed);
        placeLights(view);
        m_lighting->setMarks(render::GroundMarks(view));
    }

    void WorldView::placeLights(const render::FrameView &view) {
        const auto environment = m_dayCycle.environment();
        const float night = environment.night;
        std::vector<render::PointLight> lights;
        m_terrain.collectLights(lights, view.elapsed, night);
        m_ambience.collectLights(lights);
        m_trails.collectLights(lights, night);
        render::CollectHarvestLights(view, night, lights);
        std::ranges::copy(render::AgentLights(view, night), std::back_inserter(lights));
        std::ranges::copy(render::LifeLights(view, night), std::back_inserter(lights));
        std::ranges::copy(render::CombatLights(view, night), std::back_inserter(lights));
        render::CollectMysteryLights(view, night, lights);
        m_lighting->setEnvironment(environment, view.camera, std::move(lights));
    }

    void WorldView::draw(const render::FrameView &view, const std::span<const scene::ActionView> path, const Color pathColor) {
        const float night = m_dayCycle.environment().night;
        if (view.snapshot.width > 0 && view.snapshot.height > 0) {
            drawShadows(view, night);
        }

        ClearBackground(BLACK);
        m_lighting->drawSky(view.camera, view.elapsed);

        BeginMode3D(view.camera);
        drawSolids(view, night);
        drawGlow(view, night);
        if (!path.empty()) {
            render::DrawHistoryTrail(view, path, pathColor);
        }
        EndMode3D();
    }

    void WorldView::drawShadows(const render::FrameView &view, const float night) {
        const Vector3 center{
            static_cast<float>(view.snapshot.width - 1) * zioop::CELL_SIZE / 2.0f,
            0.0f,
            static_cast<float>(view.snapshot.height - 1) * zioop::CELL_SIZE / 2.0f
        };
        const float radius = static_cast<float>(std::max(view.snapshot.width, view.snapshot.height)) * 0.5f + 5.0f;

        m_lighting->beginShadowPass(center, radius);
        m_terrain.drawShadowCasters(*m_lighting, view.elapsed);
        m_ambience.draw(*m_lighting, view.camera);
        m_trails.drawRocks(view);
        drawBodies(view, night);
        m_lighting->endShadowPass();
    }

    void WorldView::drawSolids(const render::FrameView &view, const float night) {
        m_lighting->beginColorPass();
        m_creatures->prepare(*m_lighting);
        m_terrain.draw(*m_lighting, view.camera, view.elapsed);
        m_ambience.draw(*m_lighting, view.camera);
        m_trails.drawEarth(view);
        m_trails.drawRocks(view);
        drawBodies(view, night);
        render::DrawBells(view);
        m_lighting->endColorPass();
    }

    void WorldView::drawGlow(const render::FrameView &view, const float night) {
        m_terrain.drawGlow(view.camera, view.elapsed, night);
        m_ambience.drawGlow(view.camera, m_assets.glow());
        m_trails.drawEffects(view, night);
        render::DrawHarvestGlow(view, night);
        render::DrawMysteryGlow(view, night);
        render::DrawLevelAuras(view);
        render::DrawDragonFire(view, night);
        render::DrawStorm(view, night);
        render::DrawForge(view, night);
        render::DrawLantern(view, night);
        render::DrawLifeEffects(view, night);
        render::DrawCombatEffects(view, night);
        render::DrawRitualEffects(view);
        render::DrawLookBeams(view);
        render::DrawGiftFlights(view);
    }
}
