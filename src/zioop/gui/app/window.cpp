#include "zioop/gui/app/window.hpp"

import std;


namespace gui::app {
    Window::Window(const int width, const int height, const std::string &title) {
        std::println("Creating renderer width={} height={}", width, height);
        SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
        InitWindow(width, height, title.c_str());
        SetTargetFPS(60);
    }

    Window::~Window() {
        EnableCursor();
        CloseWindow();
    }
}
