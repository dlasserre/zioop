#pragma once

#include <raylib.h>

import std;


namespace gui::app {
    class Window {
    public:
        Window(int width, int height, const std::string &title);

        ~Window();

        Window(const Window &) = delete;

        Window &operator=(const Window &) = delete;
    };
}
