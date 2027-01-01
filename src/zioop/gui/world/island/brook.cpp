#include "zioop/gui/world/island/brook.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    void Brook::pour(const Vector2 from, const float level, const IslandOutline &outline) {
        const std::array<Vector2, 7> path{{{0.3f, -1.0f}, {0.0f, 0.0f}, {-0.8f, 2.2f}, {-0.2f, 4.4f}, {-1.9f, 6.6f}, {-2.9f, 9.4f}, {-4.9f, 14.0f}}};
        constexpr int bends = static_cast<int>(path.size()) - 3, steps = 60;
        m_out = {0.0f, 1.0f};
        m_banks = {from, from};
        float length = 0.0f;
        for (int i = 0; i < 4000; ++i) {
            const int bend = i / steps;
            const float t = static_cast<float>(i % steps) / steps;
            Vector2 p;
            if (bend < bends) {
                const Vector2 *point = path.data() + bend;
                p = Vector2Add(from, GetSplinePointCatmullRom(point[0], point[1], point[2], point[3], t));
            } else {
                p = {m_points.back().x + m_out.x * 0.05f, m_points.back().z + m_out.y * 0.05f};
            }
            if (outline.inside(p.x, p.y) < 0.02f && m_points.size() > 1) {
                return;
            }
            if (!m_points.empty()) {
                length += std::hypot(p.x - m_points.back().x, p.y - m_points.back().z);
            }
            m_points.push_back({p.x, level - 0.035f * std::max(length - 1.0f, 0.0f), p.y});
            m_banks = {Vector2Min(m_banks.min, p), Vector2Max(m_banks.max, p)};
            if (bend < bends && m_points.size() > 6) {
                const Vector3 before = m_points[m_points.size() - 6];
                m_out = Vector2Normalize({p.x - before.x, p.y - before.z});
            }
        }
    }

    Brook::Near Brook::near(const float x, const float z) const {
        Near closest{1000.0f, 0.0f, 0.0f};
        constexpr float margin = 3.0f;
        if (x < m_banks.min.x - margin || x > m_banks.max.x + margin || z < m_banks.min.y - margin || z > m_banks.max.y + margin) {
            return closest;
        }
        float along = 0.0f;
        for (std::size_t i = 0; i < m_points.size(); i += 2) {
            const float distance = std::hypot(x - m_points[i].x, z - m_points[i].z);
            if (i > 0) {
                along += std::hypot(m_points[i].x - m_points[i - 2].x, m_points[i].z - m_points[i - 2].z);
            }
            if (distance < closest.distance) {
                closest = {distance, m_points[i].y, along};
            }
        }
        return closest;
    }

    float Brook::shape(const float x, const float z, const float natural) const {
        const auto [distance, level, along] = near(x, z);
        const float wide = distance + 0.22f * valueNoise({x * 1.9f, 0.5f, z * 1.9f}, 351);
        if (wide > 2.6f) {
            return natural;
        }
        const float bed = level - 0.26f + 0.40f * smoothClamped((wide - 0.20f) / 0.45f);
        const float dug = Lerp(bed, natural, smoothClamped((wide - 0.45f) / 2.0f));
        return Lerp(std::min(natural, dug), dug, smoothClamped((along - 0.8f) / 1.0f));
    }
}
