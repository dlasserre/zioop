#include "zioop/gui/world/pond/pond_basin.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float Bank = 1.6f;
        constexpr float Hill = 2.72f;
        constexpr float Reach = 11.0f;
    }

    void PondBasin::settle(const std::size_t height, const Heights &natural) {
        m_origin = {-6.0f, static_cast<float>(height - 1) * 0.5f + 0.6f};
        m_level = std::numeric_limits<float>::max();
        for (int i = 0; i <= 24; ++i) {
            const float angle = PI * static_cast<float>(i) / 24.0f;
            const Vector2 p = toWorld(Center.x + std::cos(angle) * (Half.x + 0.9f), Center.y + std::sin(angle) * (Half.y + 0.9f));
            m_level = std::min(m_level, natural(p.x, p.y) - 0.04f);
        }
    }

    Vector2 PondBasin::toLocal(const float x, const float z) const {
        const float dx = x - m_origin.x, dz = z - m_origin.y;
        return {dx * std::cos(Angle) - dz * std::sin(Angle), dx * std::sin(Angle) + dz * std::cos(Angle)};
    }

    Vector2 PondBasin::toWorld(const float x, const float z) const {
        return {m_origin.x + x * std::cos(Angle) + z * std::sin(Angle), m_origin.y - x * std::sin(Angle) + z * std::cos(Angle)};
    }

    float PondBasin::shoreAt(const Vector2 local) const {
        const Vector2 p = Vector2Subtract(local, Center);
        const float ellipse = std::max(std::hypot(p.x / Half.x, p.y / Half.y), 0.001f);
        const float wobble = 0.55f * (valueNoise(local.x * 0.9f + 20.0f, local.y * 0.9f + 20.0f, 41) - 0.5f)
                             + 0.16f * (valueNoise(local.x * 2.7f + 20.0f, local.y * 2.7f + 20.0f, 43) - 0.5f);
        return std::hypot(p.x, p.y) * (1.0f - 1.0f / ellipse) + wobble;
    }

    float PondBasin::hillAt(const Vector2 local) const {
        const float flank = smoothClamped((std::abs(local.x) - 1.6f) / 1.7f);
        const float side = std::max(std::abs(local.x) - 1.7f, 0.0f) * 0.40f;
        const float front = std::max(local.y + 1.2f + 1.0f * flank, 0.0f) * Lerp(1.0f, 0.48f, flank);
        const float back = std::max(-7.2f - local.y, 0.0f);
        return smoothClamped(1.0f - std::hypot(side, front + back) / 1.15f);
    }

    float PondBasin::brookAt(const Vector2 local) const {
        if (local.y > -0.9f || local.y < -2.75f) {
            return 0.0f;
        }
        constexpr std::array<Vector2, 4> path{{{0.11f, -1.3f}, {0.16f, -1.6f}, {0.06f, -2.0f}, {0.26f, -2.6f}}};
        float x = path.front().x;
        for (std::size_t i = 1; i < path.size(); ++i) {
            x = Lerp(x, path[i].x, Clamp((path[i - 1].y - local.y) / (path[i - 1].y - path[i].y), 0.0f, 1.0f));
        }
        return smoothClamped((0.31f - std::abs(local.x - x)) / 0.12f) * smoothClamped((local.y + 2.75f) / 0.15f);
    }

    float PondBasin::shape(const float x, const float z, const float natural) const {
        if (std::hypot(x - m_origin.x, z - m_origin.y) > Reach) {
            return natural;
        }
        const Vector2 local = toLocal(x, z);
        const float shore = shoreAt(local);
        float height = natural;
        if (shore <= 0.0f) {
            height = m_level - 0.12f * smoothClamped(-shore / 0.3f) - 0.68f * smoothClamped((-shore - 0.2f) / 1.0f)
                     + 0.05f * (valueNoise(x * 2.1f, z * 2.1f, 47) - 0.5f);
        } else if (shore < Bank) {
            height = Lerp(m_level + 0.09f * smoothClamped(shore / 0.35f), natural, smoothClamped(shore / Bank));
        }
        const float hill = hillAt(local);
        if (hill > 0.0f) {
            const float brook = brookAt(local);
            const float uneven = 0.30f * (valueNoise(x * 0.8f, z * 0.8f, 53) - 0.35f) * smoothClamped((std::hypot(local.x, local.y + 1.8f) - 1.0f) / 1.5f);
            height = Lerp(height, m_level - Waterline + Hill + uneven * (1.0f - brook), hill) - 0.13f * brook * hill;
        }
        return height;
    }

    float PondBasin::meadow(const float x, const float z) const {
        if (std::hypot(x - m_origin.x, z - m_origin.y) > Reach) {
            return 1.0f;
        }
        const Vector2 local = toLocal(x, z);
        const float width = 2.9f - 0.95f * smoothClamped((-0.1f - local.y) / 0.8f);
        const float cliff = std::max({std::abs(local.x) - width, -0.95f - local.y, local.y - 0.6f});
        return smoothClamped((shoreAt(local) - 0.10f) / 0.35f) * smoothClamped(cliff / 0.2f) * (1.0f - brookAt(local));
    }

    float PondBasin::moss(const float x, const float z) const {
        if (std::hypot(x - m_origin.x, z - m_origin.y) > Reach) {
            return 0.0f;
        }
        const Vector2 local = toLocal(x, z);
        const float cliff = std::max({std::abs(local.x) - 3.0f, -1.2f - local.y, local.y - 0.7f});
        const float hill = hillAt(local);
        return std::max({smoothClamped(-cliff / 0.2f + 1.0f), brookAt(local), smoothClamped(hill * 8.0f) * smoothClamped((1.0f - hill) * 12.0f + 0.3f)});
    }

    bool PondBasin::hides(const Vector2 position) const {
        const Vector2 local = toLocal(position.x, position.y);
        return local.y > 0.6f && local.y < 5.6f && std::abs(local.x) < 3.9f;
    }

    std::vector<PondBasin::Area> PondBasin::areas() const {
        return {
            {toWorld(-0.8f, 1.8f), toWorld(1.0f, 1.8f), 1.95f},
            {toWorld(-2.3f, -0.35f), toWorld(2.2f, -0.35f), 0.95f},
            {toWorld(0.1f, -1.0f), toWorld(0.26f, -2.6f), 0.32f}
        };
    }
}
