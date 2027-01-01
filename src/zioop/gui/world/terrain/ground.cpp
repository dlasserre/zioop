#include "zioop/gui/world/terrain/ground.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float PATH_WIDTH = 0.21f;

        constexpr Vector2 CELL_SPOTS[8] = {
            {-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f},
            {0.0f, -0.5f}, {0.0f, 0.5f}, {-0.5f, 0.0f}, {0.5f, 0.0f}
        };
    }

    void Ground::resize(const std::size_t width, const std::size_t height) {
        m_width = width;
        m_height = height;
    }

    float Ground::heightAt(const float x, const float z) const {
        const float bend = m_island.outline().inside(x, z);
        return m_island.brook().shape(x, z, m_pond.basin().shape(x, z, naturalHeightAt(x, z)))
               - (bend < 0.7f ? 0.20f * smooth(Clamp(1.0f - bend / 0.7f, 0.0f, 1.0f)) : 0.0f);
    }

    float Ground::naturalHeightAt(const float x, const float z) const {
        float noise = fbm(x * 0.15f, z * 0.15f);
        if (hasFountain()) {
            const Vector2 center = arenaCenter();
            const float distance = std::hypot(x - center.x, z - center.y);
            if (distance < 1.3f) {
                noise = Lerp(fbm(center.x * 0.15f, center.y * 0.15f), noise, smooth(Clamp((distance - 0.65f) / 0.65f, 0.0f, 1.0f)));
            }
        }
        const float hills = smooth(Clamp(outsideDistance(x, z) / 10.0f, 0.0f, 1.0f));
        const float amplitude = 0.5f + 2.0f * hills;

        return noise * amplitude;
    }

    Vector3 Ground::normalAt(const float x, const float z) const {
        constexpr float e = 0.1f;
        const float dhdx = (heightAt(x + e, z) - heightAt(x - e, z)) / (2.0f * e);
        const float dhdz = (heightAt(x, z + e) - heightAt(x, z - e)) / (2.0f * e);
        return Vector3Normalize({-dhdx, 1.0f, -dhdz});
    }

    float Ground::outsideDistance(const float x, const float z) const {
        const float maxX = static_cast<float>(m_width) - 0.5f;
        const float maxZ = static_cast<float>(m_height) - 0.5f;
        const float dx = std::max({-0.5f - x, 0.0f, x - maxX});
        const float dz = std::max({-0.5f - z, 0.0f, z - maxZ});
        return std::hypot(dx, dz);
    }

    float Ground::meadowAt(const float x, const float z, const float bare) const {
        const float outside = outsideDistance(x, z);
        const float wild = smooth(Clamp((outside - 0.2f) / 1.5f, 0.0f, 1.0f));
        const float lawn = outside < 1.7f ? lawnAt(x, z) * 0.85f : 0.0f;
        return std::max(wild, lawn)
               * (1.0f - bare * (1.0f - 0.75f * m_pond.basin().moss(x, z)))
               * (1.0f - hearthAt(x, z))
               * m_pond.basin().meadow(x, z)
               * smooth(Clamp((m_island.brook().distance(x, z) - 0.40f) / 0.25f, 0.0f, 1.0f))
               * (0.75f + 0.25f * fbm(x * 0.4f + 77.0f, z * 0.4f + 77.0f));
    }

    float Ground::lawnAt(const float x, const float z) const {
        const float distance = std::hypot(x - std::round(x), z - std::round(z));
        const float wear = 0.14f + 0.18f * valueNoise(x * 2.3f + 90.0f, z * 2.3f + 90.0f);
        const float worn = outsideDistance(x, z) > 0.0f ? 0.0f : 0.7f * smooth(Clamp((wear - distance) / 0.14f + 0.5f, 0.0f, 1.0f));
        const float bare = outsideDistance(x, z) > 0.0f ? 0.0f : smooth(Clamp((0.17f - distance) / 0.06f, 0.0f, 1.0f));
        const float thin = 0.3f * smooth(Clamp((fbm(x * 0.8f + 140.0f, z * 0.8f + 140.0f) - 0.55f) / 0.2f, 0.0f, 1.0f));
        return (1.0f - pathAt(x, z)) * (1.0f - worn) * (1.0f - thin) * (1.0f - bare);
    }

    float Ground::pathAt(const float x, const float z) const {
        const Vector2 center = arenaCenter();
        const float dx = x - center.x, dz = z - center.y;
        const float ragged = 0.10f * (valueNoise(x * 3.1f + 51.0f, z * 3.1f + 51.0f) - 0.5f);
        const auto edge = [&](const float distance, const float width) {
            return smooth(Clamp((width - distance) / 0.12f + 0.5f, 0.0f, 1.0f));
        };

        float path = 0.0f;
        for (int side = 0; side < 4; ++side) {
            const float forward = side < 2 ? dx : dz;
            const float along = side % 2 == 0 ? forward : -forward;
            const float across = side < 2 ? dz : dx;
            if (along > 0.0f) {
                path = std::max(path, edge(std::abs(across - pathLine(side, along)) + ragged, PATH_WIDTH));
            }
        }
        if (hasFountain()) {
            path = std::max(path, edge(std::hypot(dx, dz) + ragged * 2.0f, MEDALLION_RADIUS + 0.22f));
        }
        return path;
    }

    float Ground::pathLine(const int side, const float along) {
        const float phase = static_cast<float>(side) * 37.0f;
        const float far = smooth(Clamp((along - 1.9f) / 1.6f, 0.0f, 1.0f));
        return far * (0.46f * (valueNoise(along * 0.55f + phase, 4.5f) - 0.5f)
                      + 0.15f * std::sin(along * 1.25f + phase));
    }

    float Ground::hearthAt(const float x, const float z) {
        const float distance = std::hypot(x - CampfirePosition.x, z - CampfirePosition.z);
        const float edge = 0.55f + 0.25f * valueNoise(x * 3.1f + 20.0f, z * 3.1f + 20.0f);
        return smooth(Clamp((edge - distance) / 0.35f + 0.5f, 0.0f, 1.0f));
    }

    bool Ground::inCampClearing(const float x, const float z) {
        const float dx = x - CampfirePosition.x;
        const float dz = z - CampfirePosition.z;
        return dx * dx + dz * dz < 3.2f * 3.2f;
    }

    Vector2 Ground::cellSpot(const float roll) {
        return CELL_SPOTS[static_cast<int>(roll * 8.0f) % 8];
    }

    float Ground::bareness(const float height, const Vector3 normal) {
        const float rock = Clamp((height - 0.6f) / 1.2f, 0.0f, 1.0f);
        const float steep = Clamp((1.0f - normal.y) * 4.0f, 0.0f, 1.0f);
        return std::max(rock, steep * 0.6f);
    }

    Vector2 Ground::arenaCenter() const {
        const auto middle = [](const std::size_t cells) { return static_cast<float>(cells / 2) - 0.5f + (cells % 2 == 1 ? 1.0f : 0.0f); };
        return {middle(m_width), middle(m_height)};
    }

    bool Ground::hasFountain() const {
        return std::min(m_width, m_height) >= 4;
    }

    bool Ground::hasCircle() const {
        return std::min(m_width, m_height) >= 7;
    }
}
