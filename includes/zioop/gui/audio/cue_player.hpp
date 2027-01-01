#pragma once

#include <raylib.h>

#include "zioop/gui/scene/scene_state.hpp"

import std;

namespace gui::audio {
    class CuePlayer {
    public:
        void load();

        void unload() const;

        void update(float deltaTime, const Camera3D &ears, const scene::SceneState &scene);

    private:
        enum class Cue : std::size_t { Blow, Hit, Death, Birth, LevelUp, Care, Call, Take, Gift, Step, Count };

        static constexpr std::size_t Weapons = 5;

        struct Recording {
            std::array<Sound, 3> voices{};
            std::size_t next{0};
        };

        struct Variants {
            std::vector<Recording> recordings;
            std::size_t next{0};
            double lastStart{-1.0};
        };

        void playFights(const scene::SceneState &scene, float deltaTime);

        void playLives(const scene::SceneState &scene, float deltaTime);

        void playExchanges(const scene::SceneState &scene, float deltaTime);

        void playAt(Cue cue, std::size_t agentId, const scene::SceneState &scene);

        void play(Cue cue, Vector3 place, scene::Weapon weapon = {}, float gain = 1.0f);

        Camera3D m_ears{};
        std::array<std::array<Variants, Weapons>, static_cast<std::size_t>(Cue::Count)> m_cues;
    };
}
