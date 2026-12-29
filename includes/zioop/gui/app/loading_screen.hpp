#pragma once

#include <raylib.h>

import std;


namespace gui::app {
    // The island that fills up while the files load. Its pictures are ready in assets/loading:
    // one for each loaded file, then a short film, played over the game before it appears.
    class LoadingScreen {
    public:
        LoadingScreen();

        LoadingScreen(const LoadingScreen &) = delete;

        LoadingScreen &operator=(const LoadingScreen &) = delete;

        ~LoadingScreen();

        // One more file is loaded.
        void next();

        // At the end of each frame of the game: the film, then a hole that opens on the game.
        void drawOver(float deltaTime, bool gameReady);

        // The window was closed before the game began.
        [[nodiscard]] bool closed() const {
            return m_closed;
        }

    private:
        void startReading(int picture);

        bool showReadPicture();

        void show();

        void draw() const;

        void unload();

        Texture2D m_texture{};
        Shader m_shader{};
        int m_openLoc{-1};

        std::future<Image> m_reading; // The next picture, read by another thread.
        int m_picture{0}; // The last one that was asked for.
        int m_wanted{0};

        double m_lastDraw{0.0};
        float m_waited{0.0f};
        float m_time{0.0f}; // Since the start of the film.
        bool m_closed{false};
        bool m_finished{false};
    };
}
