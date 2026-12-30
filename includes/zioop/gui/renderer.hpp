#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/history.hpp"
#include "zioop/gui/day_cycle.hpp"
#include "zioop/gui/lighting.hpp"
#include "zioop/gui/terrain.hpp"
#include "zioop/gui/ambience.hpp"
#include "zioop/gui/trails.hpp"
#include "zioop/gui/typography.hpp"
#include "zioop/gui/water.hpp"
#include "zioop/gui/creature.hpp"
#include "zioop/gui/app/window.hpp"
#include "zioop/gui/app/camera_controller.hpp"
#include "zioop/gui/app/input_controller.hpp"
#include "zioop/gui/app/loading_screen.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/audio/sound_scape.hpp"
#include "zioop/gui/net/snapshot_feed.hpp"
#include "zioop/gui/scene/scene_state.hpp"
#include "zioop/gui/ui/agent_card.hpp"
#include "zioop/gui/ui/chat.hpp"
#include "zioop/gui/ui/history_bar.hpp"
#include "zioop/gui/ui/model_bar.hpp"
#include "zioop/gui/ui/sound_control.hpp"

import std;


namespace gui {
    class Renderer {
    public:
        Renderer(int width, int height, std::string title);

        Renderer(const Renderer &) = delete;

        Renderer &operator=(const Renderer &) = delete;

        ~Renderer();

        void drawWorld();

    private:
        void updateMatrix();

        void applySnapshot(MatrixSnapshot snapshot);

        void execute(app::Command command);
        void updateSelection();

        void prepareTerrain();

        void renderScene(float deltaTime);

        [[nodiscard]] FrameView frameView() const;

        net::SnapshotFeed m_feed;
        app::Window m_window;
        app::LoadingScreen m_loading;
        std::unique_ptr<Lighting> m_lighting;
        std::unique_ptr<Water> m_water;
        std::unique_ptr<CreatureShader> m_creatures;
        assets::AssetLibrary m_assets;
        Terrain m_terrain;
        Ambience m_ambience;
        Trails m_trails;
        Typography m_typography{};
        DayCycle m_dayCycle{};
        app::CameraController m_camera;
        app::InputController m_input;

        MatrixSnapshot m_matrix;
        scene::SceneState m_scene;
        audio::SoundScape m_sound;
        ui::ChatPanel m_chat;
        ui::AgentCards m_cards;
        ui::ModelRoster m_models;
        AgentHistory m_history;
        ui::HistoryBar m_historyBar;
        ui::SoundControl m_soundControl;

        bool m_hasSnapshot{false};
        bool m_showModels{false};
        std::optional<std::size_t> m_selected;
        bool m_following{false};
        double m_lastAgentClick{-1.0};
        Vector2 m_lastClickPosition{};
        float m_elapsed{0.0f};
    };
}
