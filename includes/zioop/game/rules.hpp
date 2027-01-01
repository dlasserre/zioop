#pragma once

#include "zioop/game/resource.hpp"
#include "zioop/game/game_command.hpp"

import std;

namespace game {

    constexpr int MaxMonsters = 5;

    static constexpr std::chrono::seconds RitualTimePerLevel{5};

    constexpr std::chrono::milliseconds commandDuration(const GameCommand command) {
        using namespace std::chrono_literals;
        switch (command) {
            case GameCommand::Move: return 700ms;
            case GameCommand::Look:
            case GameCommand::Give: return 300ms;
            case GameCommand::Heal: return 1000ms;
            case GameCommand::Take:
            case GameCommand::Attack: return 500ms;
            case GameCommand::Broadcast: return 200ms;
            case GameCommand::Invocation: return 1000ms;
            case GameCommand::Inventory:
            case GameCommand::Ritual: return 0ms;
            case GameCommand::Drop: return 100ms;
        }
        return 0ms;
    }

    inline constexpr std::array<ResourceCount, MaxMonsters> InvocationRequirements{
        {
            {16, 8, 4, 0},
            {16, 8, 4, 0},
            {16, 8, 4, 0},
            {16, 8, 4, 0},
            {16, 8, 4, 0}
        }
    };
}
