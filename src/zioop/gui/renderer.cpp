#include "zioop/gui/renderer.hpp"

#include "zioop/gui/render/agent_renderer.hpp"
#include "zioop/gui/render/resource_renderer.hpp"
#include "zioop/gui/render/effects/agent_lights.hpp"
#include "zioop/gui/render/effects/level_aura.hpp"
#include "zioop/gui/render/effects/look_beam.hpp"
#include "zioop/gui/render/effects/ritual_effect.hpp"
#include "zioop/gui/ui/agent_card.hpp"
#include "zioop/gui/ui/hud.hpp"

import std;


namespace gui {
    static assets::AssetLibrary LoadAssets() {
        auto assets = assets::AssetLibrary::load();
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
        m_assets(LoadAssets()) {
        m_terrain.loadProps();
        DisableCursor();
    }

    Renderer::~Renderer() {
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
            .elapsed = m_elapsed
        };
    }

    void Renderer::updateMatrix() {
        const auto now = net::Clock::now();

        if (auto snapshot = m_feed.receive()) {
            try {
                applySnapshot(std::move(*snapshot));
            } catch (const std::exception &error) {
                std::println(std::cerr, "{}", error.what());
                m_feed.retryLater();
            }
        }

        m_feed.requestIfDue(now);
    }

    void Renderer::applySnapshot(MatrixSnapshot snapshot) {
        const bool resized =
                !m_hasSnapshot ||
                m_matrix.width != snapshot.width ||
                m_matrix.height != snapshot.height;

        m_scene.apply(m_matrix, snapshot, m_assets.agent());
        m_chat.record(m_matrix, snapshot);
        m_models.record(snapshot);
        m_matrix = std::move(snapshot);

        if (resized) {
            m_scene.clearCorpses();
            m_camera.centerOn(m_matrix);
        }
        m_hasSnapshot = true;
    }

    void Renderer::execute(const app::Command command) {
        switch (command) {
            case app::Command::Recenter:
                if (m_hasSnapshot) {
                    m_camera.centerOn(m_matrix);
                }
                break;
            case app::Command::ToggleChat:
                m_showChat = !m_showChat;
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
        }
    }

    void Renderer::renderScene(const float deltaTime) {
        m_elapsed += deltaTime;
        m_dayCycle.update(deltaTime);
        const auto environment = m_dayCycle.environment();
        const FrameView view = frameView();
        const Camera3D &camera = m_camera.camera();

        std::vector<PointLight> lights;
        m_terrain.collectLights(lights, m_elapsed, environment.night);
        std::ranges::copy(render::AgentLights(view, environment.night), std::back_inserter(lights));
        m_lighting->setEnvironment(environment, camera, std::move(lights));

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
            render::DrawAgents(view);
            render::DrawResources(view);
            m_lighting->endShadowPass();
        }

        ClearBackground(BLACK);
        m_lighting->drawSky(camera, m_elapsed);

        BeginMode3D(camera);
        m_lighting->beginColorPass();
        m_terrain.draw(*m_lighting, m_elapsed);
        render::DrawAgents(view);
        render::DrawResources(view);
        m_lighting->endColorPass();
        m_terrain.drawGlow(camera, m_elapsed, environment.night);
        render::DrawLevelAuras(view);
        render::DrawRitualEffects(view);
        render::DrawLookBeams(view);
        EndMode3D();
    }

    void Renderer::drawWorld() {
        while (!WindowShouldClose()) {
            const float deltaTime = GetFrameTime();
            updateMatrix();

            m_terrain.ensure(m_matrix.width, m_matrix.height, m_assets.ground());

            m_scene.update(m_assets.agent(), deltaTime);

            for (const auto command: m_input.poll()) {
                execute(command);
            }

            m_camera.update(deltaTime);

            renderScene(deltaTime);

            ui::DrawAgentCards(frameView(), m_typography, m_models);
            ui::DrawEnvironmentPanel(m_typography, m_dayCycle, m_input.moveKeys());
            const float reserved = 24.0f + (m_showChat ? ui::ChatPanelWidth + 12.0f : 0.0f);
            ui::DrawModelBar(m_typography, m_models, static_cast<float>(GetScreenWidth()) - reserved);
            if (m_showChat) {
                ui::DrawChatPanel(m_typography, m_chat);
            }
            EndDrawing();
        }
    }
}
