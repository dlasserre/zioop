#pragma once

#include "zioop/game/resource.hpp"

namespace game {
    class Water final : public Resource {
    public:

        [[nodiscard]] core::Type type() const noexcept override;

        [[nodiscard]] std::string_view name() const noexcept override;

        [[nodiscard]] std::chrono::seconds lifetime() const noexcept override;
    };
}
