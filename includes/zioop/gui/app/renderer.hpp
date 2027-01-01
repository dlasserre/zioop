#pragma once

#include "zioop/gui/app/camera_controller.hpp"
#include "zioop/gui/app/input_controller.hpp"
#include "zioop/gui/app/loading_screen.hpp"
#include "zioop/gui/app/selection.hpp"
#include "zioop/gui/app/window.hpp"
#include "zioop/gui/app/world_view.hpp"
#include "zioop/gui/audio/sound_scape.hpp"
#include "zioop/gui/net/snapshot_feed.hpp"
#include "zioop/gui/scene/history.hpp"
#include "zioop/gui/scene/scene_state.hpp"
#include "zioop/gui/ui/agent/agent_cards.hpp"
#include "zioop/gui/ui/chat.hpp"
#include "zioop/gui/ui/history/history_bar.hpp"
#include "zioop/gui/ui/model_bar.hpp"
#include "zioop/gui/ui/sound_control.hpp"
#include "zioop/gui/ui/typography.hpp"

import std;

namespace gui::app {
    class Renderer {
    public:
        Renderer(int width, int height, std::string title);

        Renderer(const Renderer &) = delete;

        Renderer &operator=(const Renderer &) = delete;

        ~Renderer();

        void drawWorld();

    private:
        void updateMatrix();

        void applySnapshot(scene::MatrixSnapshot snapshot);

        void execute(Command command);

        [[nodiscard]] float updateInterface();

        void updateSelection();

        [[nodiscard]] bool clickInterface(Vector2 mouse);

        [[nodiscard]] std::optional<Vector3> followedPoint() const;

        void drawScene();

        void drawInterface();

        [[nodiscard]] float rightEdge() const;

        [[nodiscard]] Rectangle modelHeader();

        [[nodiscard]] render::FrameView frameView() const;

        net::SnapshotFeed m_feed;
        Window m_window;
        LoadingScreen m_loading;
        WorldView m_world;
        ui::Typography m_typography{};
        CameraController m_camera;
        InputController m_input;

        scene::MatrixSnapshot m_matrix;
        scene::SceneState m_scene;
        audio::SoundScape m_sound;
        ui::ChatPanel m_chat;
        ui::AgentCards m_cards;
        ui::ModelRoster m_models;
        scene::AgentHistory m_history;
        ui::HistoryBar m_historyBar;
        ui::SoundControl m_soundControl;
        Selection m_selection;

        bool m_hasSnapshot{false};
        bool m_showModels{false};
    };
}
