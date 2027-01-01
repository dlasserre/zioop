#pragma once

#include "zioop/gui/render/lighting/point_light.hpp"

import std;

namespace gui::render {
    class GroundMarkings {
    public:
        static constexpr int MaxMarks = 16;
        static constexpr int TrailSlot = 12;

        void setMarks(std::vector<GroundMark> marks);

        void setMagic(Vector4 zone);

        void setTrails(Texture2D map, Vector4 place, float time);

        void shareMarks(Shader shader) const;

        void shareTrails(Shader shader) const;

        [[nodiscard]] Texture2D trailMap() const { return m_trailMap; }

    private:
        std::vector<GroundMark> m_marks;
        Vector4 m_magicZone{};
        Texture2D m_trailMap{};
        Vector4 m_trailPlace{};
        float m_trailTime{0.0f};
    };
}
