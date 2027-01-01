#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    class IslandOutline {
    public:
        void settle(std::size_t width, std::size_t height);

        [[nodiscard]] Vector2 middle() const { return m_middle; }

        [[nodiscard]] float reach(float angle) const;

        [[nodiscard]] float inside(float x, float z) const;

        [[nodiscard]] Vector2 hold(float x, float z) const;

    private:
        Vector2 m_middle{};
        std::vector<float> m_reach;
    };
}
