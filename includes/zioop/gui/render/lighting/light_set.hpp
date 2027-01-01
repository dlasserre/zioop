#pragma once

#include "zioop/gui/render/lighting/point_light.hpp"
#include "zioop/gui/render/lighting/view_frustum.hpp"

import std;

namespace gui::render {
    class LightSet {
    public:
        static constexpr int MaxLights = 64;

        void choose(std::vector<PointLight> lights, Vector3 eye, const ViewFrustum &frustum);

        void share(Shader shader) const;

    private:
        std::vector<PointLight> m_lights;
    };
}
