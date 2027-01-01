#pragma once

import std;


namespace gui::app {
    enum class Command { Recenter, ToggleChat, TogglePause, SkipHalfDay, Faster, Slower, ToggleSound };

    class InputController {
    public:
        InputController();

        [[nodiscard]] std::vector<Command> poll();

        [[nodiscard]] const std::string &moveKeys() const {
            return m_moveKeys;
        }

    private:
        std::string m_moveKeys{"WASD"};
    };
}
