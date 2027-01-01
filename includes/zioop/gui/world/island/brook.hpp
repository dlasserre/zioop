#pragma once

#include <raylib.h>

#include "zioop/gui/world/island/island_outline.hpp"

import std;

namespace gui::world {
    class Brook {
    public:
        void clear() { m_points.clear(); }

        void pour(Vector2 from, float level, const IslandOutline &outline);

        [[nodiscard]] float shape(float x, float z, float natural) const;

        [[nodiscard]] float distance(float x, float z) const { return near(x, z).distance; }

        [[nodiscard]] const std::vector<Vector3> &points() const { return m_points; }

        [[nodiscard]] Vector3 lip() const { return m_points.back(); }

        [[nodiscard]] Vector2 out() const { return m_out; }

    private:
        struct Near {
            float distance;
            float level;
            float along;
        };

        [[nodiscard]] Near near(float x, float z) const;

        struct {
            Vector2 min, max;
        } m_banks{};
        Vector2 m_out{};
        std::vector<Vector3> m_points;
    };
}
