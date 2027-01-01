#include "zioop/gui/ui/history/action_text.hpp"

import std;
import zioop.core.types;

namespace gui::ui {
    namespace {
        std::string resourceWithArticle(const std::optional<int> resource) {
            if (resource) {
                switch (static_cast<core::Type>(*resource)) {
                    case core::Type::APPLE: return "an apple";
                    case core::Type::CAKE: return "a cake";
                    case core::Type::MEAT: return "some meat";
                    case core::Type::MAGIC_WATER: return "some magic water";
                    default: break;
                }
            }
            return "an item";
        }

        std::string towards(const std::optional<int> direction) {
            if (direction) {
                switch (static_cast<core::Direction>(*direction)) {
                    case core::Direction::NORTH: return " north";
                    case core::Direction::SOUTH: return " south";
                    case core::Direction::EAST: return " east";
                    case core::Direction::WEST: return " west";
                }
            }
            return {};
        }
    }

    std::string DescribeAction(const scene::ActionView &action, const std::size_t count) {
        const auto times = count > 1 ? std::format(" {} times", count) : std::string{};
        switch (action.type) {
            case scene::ActionType::Move:
                return count > 1 ? std::format("Move {} cells", count)
                                 : "Move one cell" + towards(action.direction);
            case scene::ActionType::Look:
                return "Look" + (count > 1 ? times : towards(action.direction));
            case scene::ActionType::Inventory:
                return "Check bag" + times;
            case scene::ActionType::Take:
                return "Pick up " + resourceWithArticle(action.resource);
            case scene::ActionType::Drop:
                return "Drop " + resourceWithArticle(action.resource);
            case scene::ActionType::Give:
                return "Give " + resourceWithArticle(action.resource) +
                       (action.targetId ? std::format(" to monster {}", *action.targetId) : "");
            case scene::ActionType::Attack:
                return action.targetId ? std::format("Attack monster {}", *action.targetId) : "Attack";
            case scene::ActionType::Broadcast:
                return "Speak";
            case scene::ActionType::Heal:
                return "Heal";
            case scene::ActionType::Ritual:
                return "Perform a ritual";
            case scene::ActionType::Invocation:
                return "Summon a monster";
            case scene::ActionType::Unknown:
                break;
        }
        return action.name;
    }
}
