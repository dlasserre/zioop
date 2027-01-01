#include "zioop/gui/app/input_controller.hpp"

#include <raylib.h>

import std;

extern "C" const char *glfwGetKeyName(int key, int scancode);


namespace gui::app {
    InputController::InputController() {
        m_moveKeys.clear();
        for (const int key: {KEY_W, KEY_A, KEY_S, KEY_D}) {
            const char *name = glfwGetKeyName(key, 0);
            m_moveKeys += name != nullptr && name[0] != '\0'
                              ? static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])))
                              : static_cast<char>(key);
        }
    }

    std::vector<Command> InputController::poll() {
        std::vector<Command> commands;

        for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
            switch (character) {
                case 'r':
                case 'R':
                    commands.push_back(Command::Recenter);
                    break;
                case 'm':
                case 'M':
                    commands.push_back(Command::ToggleChat);
                    break;
                case 'p':
                case 'P':
                    commands.push_back(Command::TogglePause);
                    break;
                case 'n':
                case 'N':
                    commands.push_back(Command::SkipHalfDay);
                    break;
                case 'c':
                case 'C':
                    commands.push_back(Command::ToggleSound);
                    break;
                case '+':
                    commands.push_back(Command::Faster);
                    break;
                case '-':
                    commands.push_back(Command::Slower);
                    break;
                default:
                    break;
            }
        }

        if (IsKeyPressed(KEY_KP_ADD)) {
            commands.push_back(Command::Faster);
        }

        if (IsKeyPressed(KEY_KP_SUBTRACT)) {
            commands.push_back(Command::Slower);
        }

        return commands;
    }
}
