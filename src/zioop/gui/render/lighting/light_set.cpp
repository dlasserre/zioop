#include "zioop/gui/render/lighting/light_set.hpp"

#include <raymath.h>

import std;

namespace gui::render {
    void LightSet::choose(std::vector<PointLight> lights, const Vector3 eye, const ViewFrustum &frustum) {
        const auto rank = [&](const PointLight &light) {
            return light.priority ? 0.0f : Vector3Distance(light.position, eye);
        };
        if (lights.size() > MaxLights) {
            std::ranges::sort(lights, {}, rank);
            const float limit = rank(lights[MaxLights]);
            lights.resize(MaxLights);
            for (PointLight &light: lights) {
                light.color = Vector3Scale(light.color, Clamp((limit - rank(light)) / 2.0f, 0.0f, 1.0f));
            }
        }
        std::erase_if(lights, [&](const PointLight &light) {
            return !frustum.sees(light.position, light.radius * 2.0f);
        });
        m_lights = std::move(lights);
    }

    void LightSet::share(const Shader shader) const {
        std::array<Vector3, MaxLights> positions{};
        std::array<Vector3, MaxLights> colors{};
        std::array<float, MaxLights> radii{};
        for (std::size_t i = 0; i < m_lights.size(); ++i) {
            positions[i] = m_lights[i].position;
            colors[i] = m_lights[i].color;
            radii[i] = m_lights[i].radius;
        }

        const auto at = [&](const char *name) { return GetShaderLocation(shader, name); };
        const int count = static_cast<int>(m_lights.size());
        SetShaderValue(shader, at("pointCount"), &count, SHADER_UNIFORM_INT);
        SetShaderValueV(shader, at("pointPosition"), positions.data(), SHADER_UNIFORM_VEC3, MaxLights);
        SetShaderValueV(shader, at("pointColor"), colors.data(), SHADER_UNIFORM_VEC3, MaxLights);
        SetShaderValueV(shader, at("pointRadius"), radii.data(), SHADER_UNIFORM_FLOAT, MaxLights);
    }
}
