#include "zioop/game/cake.hpp"

namespace game {
    core::Type Cake::type() const noexcept {
        return core::Type::CAKE;
    }

    std::string_view Cake::name() const noexcept {
        return "gateau";
    }

    std::chrono::seconds Cake::lifetime() const noexcept {
        return std::chrono::seconds(300);
    }
}