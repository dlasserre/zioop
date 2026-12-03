
#include "zioop/game/water.hpp"

import std;

namespace game {

    core::Type Water::type() const noexcept {
        return core::Type::MAGIC_WATER;
    }

    std::string_view Water::name() const noexcept {
        return "Eau magique";
    }

    std::chrono::seconds Water::lifetime() const noexcept {
        return std::chrono::seconds{900};
    }
}
