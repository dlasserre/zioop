#include "zioop/game/meat.hpp"

namespace game {

    core::Type Meat::type() const noexcept {
        return core::Type::MEAT;
    }

    std::string_view Meat::name() const noexcept {
        return "Viande";
    }

    std::chrono::seconds Meat::lifetime() const noexcept {
        return std::chrono::seconds{60};
    }
}
