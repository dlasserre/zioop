#include "zioop/gui/world/island/island_outline.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr int Angles = 1440;
        constexpr float Turn = 2.0f * PI;
    }

    void IslandOutline::settle(const std::size_t width, const std::size_t height) {
        const Vector2 half{static_cast<float>(width) * 0.5f, static_cast<float>(height) * 0.5f};
        m_middle = {half.x - 0.5f, half.y - 0.5f};
        m_reach.resize(Angles);
        for (int i = 0; i < Angles; ++i) {
            const float angle = static_cast<float>(i) / Angles * Turn;
            const Vector2 way{std::cos(angle), std::sin(angle)};
            const float margin = std::min(11.5f, 9.6f + 2.6f * cloudy({way.x * 2.1f + 9.0f, 0.5f, way.y * 2.1f + 9.0f}, 2, 311)
                                 + 1.0f * cloudy({way.x * 9.0f + 40.0f, 0.5f, way.y * 9.0f + 40.0f}, 3, 331));
            float near = 0.0f, far = half.x + half.y + 20.0f;
            for (int step = 0; step < 24; ++step) {
                const float middle = (near + far) * 0.5f;
                const float outside = std::hypot(std::max(std::abs(way.x) * middle - half.x, 0.0f), std::max(std::abs(way.y) * middle - half.y, 0.0f));
                (outside < margin ? near : far) = middle;
            }
            m_reach[static_cast<std::size_t>(i)] = near;
        }
    }

    float IslandOutline::reach(const float angle) const {
        const float place = angle / Turn * Angles + Angles;
        const int first = static_cast<int>(place);
        return Lerp(m_reach[static_cast<std::size_t>(first % Angles)], m_reach[static_cast<std::size_t>((first + 1) % Angles)],
                    place - static_cast<float>(first));
    }

    float IslandOutline::inside(const float x, const float z) const {
        const float dx = x - m_middle.x, dz = z - m_middle.y;
        return reach(std::atan2(dz, dx)) - std::hypot(dx, dz);
    }

    Vector2 IslandOutline::hold(const float x, const float z) const {
        const float distance = std::hypot(x - m_middle.x, z - m_middle.y);
        const float over = -inside(x, z);
        return over <= 0.0f ? Vector2{x, z} : Vector2Lerp({x, z}, m_middle, over / distance);
    }
}
