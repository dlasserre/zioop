#pragma once

#include <raylib.h>

#include "zioop/gui/audio/sound_source.hpp"
#include "zioop/gui/scene/scene_state.hpp"

import std;


namespace gui::audio {
    // Everything that can be heard: the island day and night, and what the monsters do.
    // Without a sound card or without its files, the game goes on in silence.
    class SoundScape {
    public:
        SoundScape();

        SoundScape(const SoundScape &) = delete;

        SoundScape &operator=(const SoundScape &) = delete;

        ~SoundScape();

        // Once per frame, after the scene was updated.
        void update(float deltaTime, const Camera3D &camera, float night,
                    std::span<const SoundSource> sources, const scene::SceneState &scene);

        [[nodiscard]] float volume() const { return m_volume; } // From 0 to 1.

        [[nodiscard]] bool muted() const { return m_muted; }

        void setVolume(float volume);

        void toggleMute();

        // Keeps the volume for the next game.
        void saveSettings() const;

    private:
        // The first four have one sound for each weapon, the others only one.
        enum class Cue : std::size_t { Blow, Hit, Death, Birth, LevelUp, Care, Call, Take, Gift, Step, Count };

        static constexpr std::size_t Weapons = 5;

        // One sound. It can play several times at once, with one voice for each time.
        struct Recording {
            std::array<Sound, 3> voices{};
            std::size_t next{0};
        };

        // The same sound recorded several times, so that it does not repeat.
        struct Variants {
            std::vector<Recording> recordings;
            std::size_t next{0};
            double lastStart{-1.0};
        };

        // A long sound that starts again without a seam.
        struct Loop {
            Music music{};
            float gain{0.0f};
            float pan{0.0f};
        };

        // How a place is heard from the camera.
        struct Heard {
            float distance{0.0f};
            float pan{0.0f}; // From -1 on the left to 1 on the right.
        };

        void playLoops(float deltaTime, float night, std::span<const SoundSource> sources);

        void playCues(float deltaTime, const scene::SceneState &scene);

        void play(Cue cue, Vector3 place, scene::Weapon weapon = {}, float gain = 1.0f);

        static void playLoop(Loop &loop, float gain, float pan, float deltaTime);

        [[nodiscard]] Heard hear(Vector3 place) const;

        void applyVolume() const;

        bool m_ready{false}; // There is a sound card.
        float m_volume{1.0f};
        bool m_muted{false};
        Camera3D m_ears{};

        std::array<std::array<Variants, Weapons>, static_cast<std::size_t>(Cue::Count)> m_cues;
        Loop m_day;
        Loop m_night;
        std::array<Loop, static_cast<std::size_t>(SoundSource::Kind::Count)> m_landscape;
    };
}
