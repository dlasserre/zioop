#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    class PondBasin {
    public:
        using Heights = std::function<float(float, float)>;

        static constexpr float ANGLE = 80.0f * DEG2RAD;
        static constexpr float WATERLINE = 0.3f;
        static constexpr Vector2 CENTER{0.1f, 1.80f};
        static constexpr Vector2 HALF{2.75f, 2.05f};

        struct Area {
            Vector2 from, to;
            float radius;
        };

        void settle(std::size_t height, const Heights &natural);

        [[nodiscard]] Vector2 toLocal(float x, float z) const;

        [[nodiscard]] Vector2 toWorld(float x, float z) const;

        [[nodiscard]] float shoreAt(Vector2 local) const;

        [[nodiscard]] float hillAt(Vector2 local) const;

        [[nodiscard]] float shape(float x, float z, float natural) const;

        [[nodiscard]] float meadow(float x, float z) const;

        [[nodiscard]] float moss(float x, float z) const;

        [[nodiscard]] bool hides(Vector2 position) const;

        [[nodiscard]] std::vector<Area> areas() const;

        [[nodiscard]] Vector2 origin() const { return m_origin; }

        [[nodiscard]] Vector2 center() const { return toWorld(CENTER.x, CENTER.y); }

        [[nodiscard]] Vector2 outlet() const { return toWorld(-2.25f, 1.9f); }

        [[nodiscard]] float level() const { return m_level; }

    private:
        [[nodiscard]] float brookAt(Vector2 local) const;

        Vector2 m_origin{};
        float m_level{0.0f};
    };
}
