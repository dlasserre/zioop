#include "zioop/gui/app/loading_screen.hpp"

#include "zioop/gui/assets.hpp"

import std;


namespace gui::app {
    namespace {
        constexpr int LastLoadingPicture = 91;
        constexpr int LastPicture = 126;
        constexpr float PicturesPerSecond = 30.0f;

        constexpr float OpeningStart = 0.75f;
        constexpr float OpeningTime = 0.8f;
        constexpr float LongestWait = 2.0f; // Without a server, the game appears anyway.

        std::string picturePath(const int picture) {
            return assetPath(std::format("loading/{:03}.jpg", picture));
        }
    }

    LoadingScreen::LoadingScreen() {
        const auto path = picturePath(0);
        m_texture = LoadTexture(path.c_str());
        if (!IsTextureValid(m_texture)) {
            throw std::runtime_error("Unable to load texture " + path);
        }
        SetTextureFilter(m_texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(m_texture, TEXTURE_WRAP_CLAMP);
        m_shader = LoadShader(nullptr, assetPath("shaders/loading.fs").c_str());
        m_openLoc = GetShaderLocation(m_shader, "open");

        show();
    }

    LoadingScreen::~LoadingScreen() {
        unload();
    }

    void LoadingScreen::next() {
        m_wanted = std::min(m_wanted + 1, LastLoadingPicture);

        // Never more than 60 pictures per second: EndDrawing would wait, and the loading with it.
        if (GetTime() - m_lastDraw >= 1.0 / 60.0 && showReadPicture()) {
            show();
        }
    }

    void LoadingScreen::drawOver(const float deltaTime, const bool gameReady) {
        if (m_finished) {
            return;
        }
        const float step = std::min(deltaTime, 0.05f); // The first frames of the game are slow.
        m_waited += step;
        if (gameReady || m_time > 0.0f || m_waited > LongestWait) {
            m_time += step;
        }

        m_wanted = std::min(LastLoadingPicture + static_cast<int>(m_time * PicturesPerSecond), LastPicture);
        showReadPicture();

        const float open = (m_time - OpeningStart) / OpeningTime;
        if (open >= 1.0f) {
            unload();
            m_finished = true;
        } else if (open > 0.0f) {
            SetShaderValue(m_shader, m_openLoc, &open, SHADER_UNIFORM_FLOAT);
            BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
            BeginShaderMode(m_shader);
            draw();
            EndShaderMode();
            EndBlendMode();
        } else {
            draw();
        }
    }

    void LoadingScreen::startReading(const int picture) {
        m_picture = picture;
        m_reading = std::async(std::launch::async, [path = picturePath(picture)] {
            return LoadImage(path.c_str());
        });
    }

    // Shows the picture that was being read, and starts to read the newest one. False when nothing changed.
    bool LoadingScreen::showReadPicture() {
        bool changed = false;
        if (m_reading.valid()) {
            if (m_reading.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
                return false;
            }
            const Image image = m_reading.get();
            changed = image.width == m_texture.width && image.height == m_texture.height &&
                      image.format == m_texture.format;
            if (changed) {
                UpdateTexture(m_texture, image.data);
            }
            UnloadImage(image);
        }
        if (m_picture < m_wanted) {
            startReading(m_wanted);
        }
        return changed;
    }

    void LoadingScreen::show() {
        BeginDrawing();
        draw();
        EndDrawing();
        m_lastDraw = GetTime();
        m_closed = m_closed || WindowShouldClose();
    }

    // Fills the window without changing the shape of the picture: what sticks out is cut.
    void LoadingScreen::draw() const {
        const auto width = static_cast<float>(GetScreenWidth());
        const auto height = static_cast<float>(GetScreenHeight());
        const auto pictureWidth = static_cast<float>(m_texture.width);
        const auto pictureHeight = static_cast<float>(m_texture.height);

        const float scale = std::max(width / pictureWidth, height / pictureHeight);
        const Vector2 seen{width / scale, height / scale};
        const Rectangle source{(pictureWidth - seen.x) / 2.0f, (pictureHeight - seen.y) / 2.0f, seen.x, seen.y};
        DrawTexturePro(m_texture, source, {0.0f, 0.0f, width, height}, {}, 0.0f, WHITE);
    }

    void LoadingScreen::unload() {
        if (m_reading.valid()) {
            UnloadImage(m_reading.get());
        }
        UnloadTexture(m_texture);
        UnloadShader(m_shader);
        m_texture = {};
        m_shader = {};
    }
}
