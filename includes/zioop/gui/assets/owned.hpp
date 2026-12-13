#pragma once

#include <raylib.h>

import std;


namespace gui::assets {
    template<class T, auto Unload>
    class Owned {
    public:
        Owned() = default;

        explicit Owned(T value) noexcept : m_value(std::move(value)), m_owned(true) {
        }

        Owned(const Owned &) = delete;

        Owned &operator=(const Owned &) = delete;

        Owned(Owned &&other) noexcept
            : m_value(std::exchange(other.m_value, T{})),
              m_owned(std::exchange(other.m_owned, false)) {
        }

        Owned &operator=(Owned &&other) noexcept {
            if (this != &other) {
                reset();
                m_value = std::exchange(other.m_value, T{});
                m_owned = std::exchange(other.m_owned, false);
            }
            return *this;
        }

        ~Owned() {
            reset();
        }

        void reset() noexcept {
            if (m_owned) {
                Unload(m_value);
                m_owned = false;
            }
            m_value = T{};
        }

        [[nodiscard]] const T &get() const noexcept {
            return m_value;
        }

        [[nodiscard]] const T *operator->() const noexcept {
            return &m_value;
        }

    private:
        T m_value{};
        bool m_owned{false};
    };

    inline void UnloadTextureResource(const Texture2D texture) {
        UnloadTexture(texture);
    }

    using OwnedTexture = Owned<Texture2D, &UnloadTextureResource>;
}
