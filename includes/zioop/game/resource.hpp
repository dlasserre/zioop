#pragma once

import std;

import zioop.core.types;

namespace game {
    class Cell;

    using std::chrono_literals::operator""s;

    inline constexpr auto ResourceKind =
        std::to_underlying(core::Type::Count);

    using ResourceCount = std::array<std::size_t, ResourceKind>;

    inline constexpr std::array Lifetimes{
        300s,
        300s,
        300s,
        300s
    };

    inline constexpr std::array<std::string_view, ResourceKind> Names{
        "Apple",
        "Cake",
        "Meat",
        "Magic water"
    };

    static_assert(Lifetimes.size() == ResourceKind);
    static_assert(Names.size() == ResourceKind);

    using Clock = std::chrono::steady_clock;

    struct Resource {
        core::Type type{};
        Clock::time_point expiresAt = Clock::time_point::max();

        [[nodiscard]] bool isRotten(const Clock::time_point now) const noexcept {
            return now >= expiresAt;
        }
    };
}
