#include "zioop/gui/render/lighting/ground_markings.hpp"

import std;

namespace gui::render {
    void GroundMarkings::setMarks(std::vector<GroundMark> marks) {
        std::ranges::sort(marks, std::ranges::greater{}, &GroundMark::strength);
        if (marks.size() > MaxMarks) {
            marks.resize(MaxMarks);
        }
        m_marks = std::move(marks);
    }

    void GroundMarkings::setMagic(const Vector4 zone) {
        m_magicZone = zone;
    }

    void GroundMarkings::setTrails(const Texture2D map, const Vector4 place, const float time) {
        m_trailMap = map;
        m_trailPlace = place;
        m_trailTime = time;
    }

    void GroundMarkings::shareMarks(const Shader shader) const {
        const int location = GetShaderLocation(shader, "markCount");
        if (location < 0) {
            return;
        }
        std::array<Vector4, MaxMarks> places{};
        std::array<Vector3, MaxMarks> styles{};
        for (std::size_t i = 0; i < m_marks.size(); ++i) {
            const auto &[position, radius, strength, heat, storm] = m_marks[i];
            places[i] = {position.x, position.z, radius, strength};
            styles[i] = {heat, storm ? 1.0f : 0.0f, position.y};
        }
        const int count = static_cast<int>(m_marks.size());
        SetShaderValue(shader, location, &count, SHADER_UNIFORM_INT);
        SetShaderValueV(shader, GetShaderLocation(shader, "markPlace"), places.data(), SHADER_UNIFORM_VEC4, MaxMarks);
        SetShaderValueV(shader, GetShaderLocation(shader, "markStyle"), styles.data(), SHADER_UNIFORM_VEC3, MaxMarks);
    }

    void GroundMarkings::shareTrails(const Shader shader) const {
        constexpr int slot = TrailSlot;
        SetShaderValue(shader, GetShaderLocation(shader, "magicZone"), &m_magicZone, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, GetShaderLocation(shader, "trailMap"), &slot, SHADER_UNIFORM_INT);
        SetShaderValue(shader, GetShaderLocation(shader, "trailPlace"), &m_trailPlace, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, GetShaderLocation(shader, "trailTime"), &m_trailTime, SHADER_UNIFORM_FLOAT);
    }
}
