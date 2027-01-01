#pragma once

#include <raylib.h>

#include "zioop/gui/scene/snapshot.hpp"

import std;

namespace gui::app {
    class Selection {
    public:
        void selectNext(const scene::MatrixSnapshot &snapshot);

        [[nodiscard]] bool click(std::optional<std::size_t> picked, Vector2 mouse);

        void clear();

        void stopFollowing() { m_following = false; }

        void forgetClick() { m_lastClick = -1.0; }

        [[nodiscard]] std::optional<std::size_t> agent() const { return m_agent; }

        [[nodiscard]] std::optional<std::size_t> followed() const { return m_following ? m_agent : std::nullopt; }

    private:
        std::optional<std::size_t> m_agent;
        bool m_following{false};
        double m_lastClick{-1.0};
        Vector2 m_lastPosition{};
    };
}
