#include "zioop/gui/app/renderer.hpp"

#include "zioop/gui/ui/combat_numbers.hpp"
#include "zioop/gui/ui/history/action_icon.hpp"
#include "zioop/gui/ui/hud.hpp"

import std;

namespace gui::app {
    Renderer::Renderer(const int width, const int height, std::string title)
        : m_window(width, height, title),
          m_world([this] { m_loading.next(); }) {
        EnableCursor();
    }

    Renderer::~Renderer() {
        m_typography.unload();
    }

    void Renderer::drawWorld() {
        while (!WindowShouldClose() && !m_loading.closed()) {
            const float deltaTime = GetFrameTime();
            updateMatrix();
            m_world.settle(m_matrix);
            m_scene.update(deltaTime, m_world.terrain().obstacle());
            for (const auto command: m_input.poll()) {
                execute(command);
            }

            const float wheel = updateInterface();
            updateSelection();
            m_camera.update(deltaTime, wheel, followedPoint());
            m_sound.update(deltaTime, m_camera.camera(), m_world.dayCycle().environment().night,
                           m_world.terrain().soundSources(), m_scene);

            m_world.advance(deltaTime);
            m_world.prepare(deltaTime, frameView());
            BeginDrawing();
            drawScene();
            drawInterface();
            m_loading.drawOver(deltaTime, m_hasSnapshot);
            EndDrawing();
        }
    }

    void Renderer::updateMatrix() {
        const auto now = net::Clock::now();

        m_history.follow(m_selection.agent());
        if (auto update = m_feed.receive()) {
            try {
                applySnapshot(std::move(update->snapshot));
                m_history.follow(m_selection.agent());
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

    void Renderer::applySnapshot(scene::MatrixSnapshot snapshot) {
        const bool resized =
                !m_hasSnapshot ||
                m_matrix.width != snapshot.width ||
                m_matrix.height != snapshot.height;

        m_scene.apply(m_matrix, snapshot, m_world.assets());
        m_chat.record(m_matrix, snapshot);
        m_models.record(snapshot);
        m_matrix = std::move(snapshot);

        const auto selected = m_selection.agent();
        if (resized || (selected && !m_matrix.agents.contains(*selected))) {
            m_selection.clear();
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
                m_selection.stopFollowing();
                if (m_hasSnapshot) {
                    m_camera.centerOn(m_matrix);
                }
                break;
            case app::Command::ToggleChat:
                m_chat.toggle();
                break;
            case app::Command::TogglePause:
                m_world.dayCycle().togglePause();
                break;
            case app::Command::SkipHalfDay:
                m_world.dayCycle().advance(12.0f);
                break;
            case app::Command::Faster:
                m_world.dayCycle().faster();
                break;
            case app::Command::Slower:
                m_world.dayCycle().slower();
                break;
            case app::Command::ToggleSound:
                m_sound.toggleMute();
                break;
        }
    }

    float Renderer::updateInterface() {
        const Vector2 mouse = GetMousePosition();
        const float wheel = GetMouseWheelMove();
        const bool scrolled = m_chat.update(m_typography, mouse, wheel);
        m_historyBar.update(m_history, rightEdge(), mouse);

        const auto header = modelHeader();
        m_soundControl.update(m_sound, {header.x + header.width + 6.0f, header.y});
        return scrolled ? 0.0f : wheel;
    }

    void Renderer::updateSelection() {
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsKeyDown(KEY_F1)) {
            return;
        }
        if (IsKeyPressed(KEY_TAB)) {
            m_selection.selectNext(m_matrix);
        }
        const Vector2 mouse = GetMousePosition();
        if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || clickInterface(mouse)) {
            return;
        }
        m_showModels = false;
        if (m_selection.click(ui::pickAgent(frameView(), mouse), mouse)) {
            m_camera.beginFollow(*followedPoint());
        }
    }

    bool Renderer::clickInterface(const Vector2 mouse) {
        if (m_soundControl.contains(mouse)) {
            return true;
        }
        if (CheckCollisionPointRec(mouse, modelHeader())) {
            m_showModels = !m_showModels;
            m_selection.forgetClick();
            return true;
        }
        return (m_showModels && CheckCollisionPointRec(mouse, ui::modelListBounds(m_models))) ||
               m_historyBar.contains(mouse) ||
               m_chat.contains(mouse);
    }

    std::optional<Vector3> Renderer::followedPoint() const {
        const auto followed = m_selection.followed();
        if (!followed) {
            return std::nullopt;
        }
        const render::FrameView view = frameView();
        const scene::AgentView &agent = m_matrix.agents.at(*followed);
        Vector3 point = view.agentFeet(*followed, agent);
        point.y += view.agentBody(*followed, agent).height * 0.5f;
        return point;
    }

    void Renderer::drawScene() {
        const auto path = m_historyBar.hoveredPath();
        m_world.draw(frameView(), path, path.empty() ? BLANK : ui::actionColor(path.back().type));
    }

    void Renderer::drawInterface() {
        const render::FrameView view = frameView();
        m_historyBar.draw(view, m_typography, m_models);
        m_cards.draw(view, m_typography, m_models, rightEdge());
        ui::drawCombatNumbers(view, m_typography);
        if (IsKeyDown(KEY_F1)) {
            ui::drawEnvironmentPanel(m_typography, m_world.dayCycle(), m_input.moveKeys());
        } else {
            ui::drawModelBar(m_typography, m_models, ui::modelSummary(m_world.dayCycle().clock(), m_models), m_showModels);
            m_soundControl.draw(m_sound);
        }
        m_chat.draw(m_typography, m_models);
    }

    float Renderer::rightEdge() const {
        return static_cast<float>(GetScreenWidth()) - (m_chat.visible() ? ui::ChatPanelWidth + 8.0f : 8.0f);
    }

    Rectangle Renderer::modelHeader() {
        return ui::modelHeaderBounds(m_typography, ui::modelSummary(m_world.dayCycle().clock(), m_models));
    }

    render::FrameView Renderer::frameView() const {
        return m_world.frame(m_camera.camera(), m_matrix, m_scene, m_selection.agent());
    }
}
