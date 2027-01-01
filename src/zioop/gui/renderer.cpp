#include "zioop/gui/renderer.hpp"

#include "zioop/gui/render/agent_renderer.hpp"
#include "zioop/gui/render/mystery_box_renderer.hpp"
#include "zioop/gui/render/resource_renderer.hpp"
#include "zioop/gui/render/effects/agent_lights.hpp"
#include "zioop/gui/render/effects/level_aura.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"
#include "zioop/gui/render/effects/life_effects.hpp"
#include "zioop/gui/render/effects/combat_effects.hpp"
#include "zioop/gui/render/effects/history_trail.hpp"
#include "zioop/gui/render/effects/look_beam.hpp"
#include "zioop/gui/render/effects/ritual_effect.hpp"
#include "zioop/gui/ui/agent_card.hpp"
#include "zioop/gui/ui/combat_numbers.hpp"
#include "zioop/gui/ui/hud.hpp"
#include <raymath.h>

import std;


namespace gui {
    static assets::AssetLibrary LoadAssets(const std::function<void()> &loaded) {
        auto assets = assets::AssetLibrary::load(loaded);
        if (!assets) {
            throw std::runtime_error(assets.error().message);
        }
        return std::move(*assets);
    }

    Renderer::Renderer(
        const int width,
        const int height,
        std::string title
    ) : m_window(width, height, title),
        m_lighting(std::make_unique<Lighting>()),
        m_water(std::make_unique<Water>()),
        m_creatures(std::make_unique<CreatureShader>()),
        m_assets(LoadAssets([this] { m_loading.next(); })) {
        m_terrain.loadProps([this] { m_loading.next(); });
        m_ambience.load();
        m_trails.load();
        EnableCursor();
    }

    Renderer::~Renderer() {
        m_trails.unload();
        m_ambience.unload();
        m_terrain.unload();
        m_typography.unload();
    }

    FrameView Renderer::frameView() const {
        return {
            .camera = m_camera.camera(),
            .snapshot = m_matrix,
            .scene = m_scene,
            .assets = m_assets,
            .terrain = m_terrain,
            .lighting = *m_lighting,
            .water = *m_water,
            .creatures = *m_creatures,
            .elapsed = m_elapsed,
            .selected = m_selected
        };
    }

    void Renderer::updateMatrix() {
        const auto now = net::Clock::now();

        m_history.follow(m_selected);
        if (auto update = m_feed.receive()) {
            try {
                applySnapshot(std::move(update->snapshot));
                m_history.follow(m_selected);
                if (update->history) {
                    m_history.merge(std::move(*update->history));
                }
            } catch (const std::exception &error) {
                std::println(std::cerr, "{}", error.what());
                m_feed.retryLater();
            }
        }

        m_feed.requestIfDue(now, m_history);
    }

    void Renderer::applySnapshot(MatrixSnapshot snapshot) {
        const bool resized =
                !m_hasSnapshot ||
                m_matrix.width != snapshot.width ||
                m_matrix.height != snapshot.height;

        m_scene.apply(m_matrix, snapshot, m_assets);
        m_chat.record(m_matrix, snapshot);
        m_models.record(snapshot);
        m_matrix = std::move(snapshot);

        if (resized || (m_selected && !m_matrix.agents.contains(*m_selected))) {
            m_selected.reset();
            m_following = false;
            m_lastAgentClick = -1.0;
        }
        if (resized) {
            m_scene.clearCorpses();
            if (m_hasSnapshot) {
                m_camera.centerOn(m_matrix);
            } else {
                m_camera.arrive(m_matrix);
            }
        }
        m_hasSnapshot = true;
    }

    void Renderer::execute(const app::Command command) {
        switch (command) {
            case app::Command::Recenter:
                m_following = false;
                if (m_hasSnapshot) {
                    m_camera.centerOn(m_matrix);
                }
                break;
            case app::Command::ToggleChat:
                m_chat.toggle();
                break;
            case app::Command::TogglePause:
                m_dayCycle.togglePause();
                break;
            case app::Command::SkipHalfDay:
                m_dayCycle.advance(12.0f);
                break;
            case app::Command::Faster:
                m_dayCycle.faster();
                break;
            case app::Command::Slower:
                m_dayCycle.slower();
                break;
            case app::Command::ToggleSound:
                m_sound.toggleMute();
                break;
        }
    }

    void Renderer::updateSelection() {
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsKeyDown(KEY_F1)) return;

        if (IsKeyPressed(KEY_TAB) && !m_matrix.agents.empty()) {
            auto next = m_selected ? m_matrix.agents.upper_bound(*m_selected) : m_matrix.agents.begin();
            if (next == m_matrix.agents.end()) next = m_matrix.agents.begin();
            m_selected = next->first;
            m_lastAgentClick = -1.0;
        }
        const Vector2 mouse = GetMousePosition();
        if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || m_soundControl.contains(mouse)) return;

        const auto header = ui::ModelHeaderBounds(m_typography, ui::ModelSummary(m_dayCycle.clock(), m_models));
        if (CheckCollisionPointRec(mouse, header)) {
            m_showModels = !m_showModels;
            m_lastAgentClick = -1.0;
            return;
        }
        if ((m_showModels && CheckCollisionPointRec(mouse, ui::ModelListBounds(m_models))) ||
            m_historyBar.contains(mouse) ||
            m_chat.contains(mouse)) return;
        m_showModels = false;

        const auto picked = ui::PickAgent(frameView(), mouse);
        const double now = GetTime();
        const bool sameAgent = picked && picked == m_selected;
        const bool doubleClick = sameAgent && now - m_lastAgentClick <= 0.4 &&
                                 Vector2DistanceSqr(mouse, m_lastClickPosition) <= 64.0f;
        if (doubleClick && !m_following) {
            const AgentView &agent = m_matrix.agents.at(*picked);
            const Vector3 feet = frameView().agentFeet(*picked, agent);
            m_camera.beginFollow({feet.x, feet.y + frameView().agentBody(*picked, agent).height * 0.5f, feet.z});
        }
        m_following = doubleClick || (sameAgent && m_following);
        m_selected = picked;
        m_lastAgentClick = picked && !doubleClick ? now : -1.0;
        m_lastClickPosition = mouse;
    }

    void Renderer::prepareTerrain() {
        if (m_terrain.ensure(m_matrix.width, m_matrix.height, m_assets.ground())) {
            m_ambience.settle(m_terrain, m_matrix.width, m_matrix.height);
            m_trails.settle(m_matrix.width, m_matrix.height);
        }
    }

    void Renderer::renderScene(const float deltaTime) {
        m_elapsed += deltaTime;
        m_dayCycle.update(deltaTime);
        const auto environment = m_dayCycle.environment();
        const FrameView view = frameView();
        const Camera3D &camera = m_camera.camera();

        m_ambience.update(m_elapsed, environment.night);
        m_ambience.prepare(*m_lighting);
        m_trails.update(deltaTime, view);
        m_trails.paint(*m_lighting, m_elapsed);

        std::vector<PointLight> lights;
        m_terrain.collectLights(lights, m_elapsed, environment.night);
        m_ambience.collectLights(lights);
        m_trails.collectLights(lights, environment.night);
        render::CollectHarvestLights(view, environment.night, lights);
        std::ranges::copy(render::AgentLights(view, environment.night), std::back_inserter(lights));
        std::ranges::copy(render::LifeLights(view, environment.night), std::back_inserter(lights));
        std::ranges::copy(render::CombatLights(view, environment.night), std::back_inserter(lights));
        render::CollectMysteryLights(view, environment.night, lights);
        m_lighting->setEnvironment(environment, camera, std::move(lights));
        m_lighting->setMarks(render::GroundMarks(view));

        BeginDrawing();

        if (m_matrix.width > 0 && m_matrix.height > 0) {
            const Vector3 center{
                static_cast<float>(m_matrix.width - 1) * zioop::CELL_SIZE / 2.0f,
                0.0f,
                static_cast<float>(m_matrix.height - 1) * zioop::CELL_SIZE / 2.0f
            };
            const float radius = static_cast<float>(std::max(m_matrix.width, m_matrix.height)) * 0.5f + 5.0f;

            m_lighting->beginShadowPass(center, radius);
            m_terrain.drawShadowCasters(*m_lighting, m_elapsed);
            m_ambience.draw(*m_lighting, camera);
            m_trails.drawRocks(view);
            render::DrawAgents(view);
            render::DrawMysteryBoxes(view);
            render::DrawResources(view, environment.night);
            m_lighting->endShadowPass();
        }

        ClearBackground(BLACK);
        m_lighting->drawSky(camera, m_elapsed);

        BeginMode3D(camera);
        m_lighting->beginColorPass();
        m_creatures->prepare(*m_lighting);
        m_terrain.draw(*m_lighting, camera, m_elapsed);
        m_ambience.draw(*m_lighting, camera);
        m_trails.drawEarth(view);
        m_trails.drawRocks(view);
        render::DrawAgents(view);
        render::DrawMysteryBoxes(view);
        render::DrawResources(view, environment.night);
        render::DrawBells(view);
        m_lighting->endColorPass();
        m_terrain.drawGlow(camera, m_elapsed, environment.night);
        m_ambience.drawGlow(camera, m_assets.glow());
        m_trails.drawEffects(view, environment.night);
        render::DrawHarvestGlow(view, environment.night);
        render::DrawMysteryGlow(view, environment.night);
        render::DrawLevelAuras(view);
        render::DrawDragonFire(view, environment.night);
        render::DrawStorm(view, environment.night);
        render::DrawForge(view, environment.night);
        render::DrawLantern(view, environment.night);
        render::DrawLifeEffects(view, environment.night);
        render::DrawCombatEffects(view, environment.night);
        render::DrawRitualEffects(view);
        render::DrawLookBeams(view);
        render::DrawGiftFlights(view);
        if (const auto path = m_historyBar.hoveredPath(); !path.empty()) {
            render::DrawHistoryTrail(view, path, ui::ActionColor(path.back().type));
        }
        EndMode3D();
    }

    void Renderer::drawWorld() {
        while (!WindowShouldClose() && !m_loading.closed()) {
            const float deltaTime = GetFrameTime();
            updateMatrix();

            prepareTerrain();

            m_scene.update(deltaTime, m_terrain.obstacle());

            for (const auto command: m_input.poll()) {
                execute(command);
            }

            const float rightEdge = GetScreenWidth() - (m_chat.visible() ? ui::ChatPanelWidth + 8.0f : 8.0f);
            const float wheel = GetMouseWheelMove();
            const bool scrolled = m_chat.update(m_typography, GetMousePosition(), wheel);
            m_historyBar.update(m_history, rightEdge, GetMousePosition());

            const auto header = ui::ModelHeaderBounds(m_typography, ui::ModelSummary(m_dayCycle.clock(), m_models));
            m_soundControl.update(m_sound, {header.x + header.width + 6.0f, header.y});

            updateSelection();
            std::optional<Vector3> focus;
            if (m_following && m_selected) {
                const AgentView &agent = m_matrix.agents.at(*m_selected);
                focus = frameView().agentFeet(*m_selected, agent);
                focus->y += frameView().agentBody(*m_selected, agent).height * 0.5f;
            }
            m_camera.update(deltaTime, scrolled ? 0.0f : wheel, focus);

            m_sound.update(deltaTime, m_camera.camera(), m_dayCycle.environment().night, m_terrain.soundSources(), m_scene);

            renderScene(deltaTime);

            m_historyBar.draw(frameView(), m_typography, m_models);
            m_cards.draw(frameView(), m_typography, m_models, rightEdge);
            ui::DrawCombatNumbers(frameView(), m_typography);
            if (IsKeyDown(KEY_F1)) {
                ui::DrawEnvironmentPanel(m_typography, m_dayCycle, m_input.moveKeys());
            } else {
                ui::DrawModelBar(m_typography, m_models, ui::ModelSummary(m_dayCycle.clock(), m_models), m_showModels);
                m_soundControl.draw(m_sound);
            }
            m_chat.draw(m_typography, m_models);
            m_loading.drawOver(deltaTime, m_hasSnapshot);
            EndDrawing();
        }
    }
}
