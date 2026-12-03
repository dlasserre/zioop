#pragma once

import std;

import zioop.core.types;

namespace game {

    inline constexpr std::size_t RESOURCE_KIND = 4;

    class Meat;
    class Apple;
    class Cake;
    class Water;

    class Resource {
    public:
        using Clock = std::chrono::steady_clock;
        using ResourceCount = std::array<std::size_t, RESOURCE_KIND>;

        virtual ~Resource() = default;

        [[nodiscard]] virtual core::Type type() const noexcept = 0;
        [[nodiscard]] virtual std::string_view name() const noexcept = 0;
        [[nodiscard]] virtual std::chrono::seconds lifetime() const noexcept = 0;

        void startRotting(const Clock::time_point now) {
            m_expiresAt = now + lifetime();
        }

        [[nodiscard]] bool isRotten(const Clock::time_point now) const {
            return now >= m_expiresAt;
        }

        static std::unique_ptr<Resource> create(core::Type type);

    protected:
        Clock::time_point m_expiresAt = Clock::time_point::max();

    private:

        template <typename T>
        static std::unique_ptr<Resource> make() {
            return std::make_unique<T>();
        }
    };
}
