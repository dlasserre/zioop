
#include "zioop/game/apple.hpp"

import std;

namespace game {

    core::Type Apple::type() const noexcept {
        return core::Type::APPLE;
    }

    std::string_view Apple::name() const noexcept {
        return "Pomme";
    }

    std::chrono::seconds Apple::lifetime() const noexcept {
        return std::chrono::seconds{300};
    }
}
