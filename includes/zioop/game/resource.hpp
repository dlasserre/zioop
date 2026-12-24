#pragma once

import std;

import zioop.core.types;

namespace game {
    class Cell;

    using std::chrono_literals::operator""s;

    inline constexpr auto RESOURCE_KIND =
        std::to_underlying(core::Type::COUNT);

    using ResourceCount = std::array<std::size_t, RESOURCE_KIND>;

    inline constexpr std::array lifetimes{
        300s,
        300s,
        300s,
        300s
    };

    inline constexpr std::array<std::string_view, RESOURCE_KIND> names{
        "Pomme",
        "Gateau",
        "Viande",
        "Eau magique"
    };

    static_assert(lifetimes.size() == RESOURCE_KIND);
    static_assert(names.size() == RESOURCE_KIND);

    using Clock = std::chrono::steady_clock;

    struct Resource {
        core::Type type{};
        Clock::time_point expiresAt = Clock::time_point::max();

        Cell* cell = nullptr;
        std::size_t m_subCellIndex{};

        [[nodiscard]] bool isRotten(const Clock::time_point now) const noexcept {
            return now >= expiresAt;
        }
    };
}
