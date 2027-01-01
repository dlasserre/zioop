#pragma once

#include <raylib.h>

import std;


namespace gui::app {
    class LoadingScreen {
    public:
        LoadingScreen();

        LoadingScreen(const LoadingScreen &) = delete;

        LoadingScreen &operator=(const LoadingScreen &) = delete;

        ~LoadingScreen();

        void next();

        void drawOver(float deltaTime, bool gameReady);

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

        std::future<Image> m_reading;
        int m_picture{0};
        int m_wanted{0};

        double m_lastDraw{0.0};
        float m_waited{0.0f};
        float m_time{0.0f};
        bool m_closed{false};
        bool m_finished{false};
    };
}
