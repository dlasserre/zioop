#pragma once

#include <raylib.h>

#include "zioop/gui/world/island/island.hpp"
#include "zioop/gui/world/pond/pond.hpp"

import std;

namespace gui::world {
    class Ground {
    public:
        static constexpr int MARGIN = 12;
        static constexpr int RESOLUTION = 8;
        static constexpr float MEDALLION_RADIUS = 0.50f;
        static constexpr Vector3 CampfirePosition{-2.4f, 0.0f, -2.4f};

        Ground(const Pond &pond, const Island &island) : m_pond(pond), m_island(island) {
        }

        void resize(std::size_t width, std::size_t height);

        [[nodiscard]] std::size_t width() const { return m_width; }

        [[nodiscard]] std::size_t height() const { return m_height; }

        [[nodiscard]] const Pond &pond() const { return m_pond; }

        [[nodiscard]] const Island &island() const { return m_island; }

        [[nodiscard]] float heightAt(float x, float z) const;

        [[nodiscard]] float naturalHeightAt(float x, float z) const;

        [[nodiscard]] Vector3 normalAt(float x, float z) const;

        [[nodiscard]] float outsideDistance(float x, float z) const;

        [[nodiscard]] float meadowAt(float x, float z, float bare) const;

        [[nodiscard]] float pathAt(float x, float z) const;

        [[nodiscard]] static float pathLine(int side, float along);

        [[nodiscard]] static float hearthAt(float x, float z);

        [[nodiscard]] static bool inCampClearing(float x, float z);

        [[nodiscard]] static Vector2 cellSpot(float roll);

        [[nodiscard]] static float bareness(float height, Vector3 normal);

        [[nodiscard]] Vector2 arenaCenter() const;

        [[nodiscard]] bool hasFountain() const;

        [[nodiscard]] bool hasCircle() const;

    private:
        [[nodiscard]] float lawnAt(float x, float z) const;

        const Pond &m_pond;
        const Island &m_island;
        std::size_t m_width{0};
        std::size_t m_height{0};
    };
}
