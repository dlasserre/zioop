#pragma once

#include "zioop/game/resource.hpp"
#include "zioop/game/game_command.hpp"

import std;

namespace game {

    constexpr int MAX_MONSTERS = 5;

    static constexpr std::chrono::seconds RitualTimePerLevel{5};

    constexpr std::chrono::milliseconds commandDuration(const GameCommand command) {
        using namespace std::chrono_literals;
        switch (command) {
            case GameCommand::MOVE: return 700ms;
            case GameCommand::LOOK:
            case GameCommand::GIVE: return 300ms;
            case GameCommand::HEAL: return 1000ms;
            case GameCommand::TAKE:
            case GameCommand::ATTACK: return 500ms;
            case GameCommand::BROADCAST: return 200ms;
            case GameCommand::INVOCATION: return 1000ms;
            case GameCommand::INVENTORY:
            case GameCommand::RITUAL: return 0ms;
            case GameCommand::DROP: return 100ms;
        }
        return 0ms;
    }

    inline constexpr std::array<ResourceCount, MAX_MONSTERS> requirementsAgentInvocation{
        {
            {10, 5, 3 , 0},
            {30, 6, 2, 0},
            {40, 7, 3, 0},
            {50, 8, 4, 0},
            {60, 9, 5, 0}
        }
    };
}
