#pragma once

#include "zioop/gui/world/day_cycle.hpp"

import std;

namespace gui::render {
    class Sky {
    public:
        Sky();

        Sky(const Sky &) = delete;

        Sky &operator=(const Sky &) = delete;

        ~Sky();

        void draw(const world::DayCycle::Environment &environment, const Camera3D &camera, float time) const;

    private:
        Shader m_shader{};
        int m_resolutionLoc{-1};
        int m_forwardLoc{-1};
        int m_rightLoc{-1};
        int m_upLoc{-1};
        int m_tanHalfFovLoc{-1};
        int m_sunDirectionLoc{-1};
        int m_sunColorLoc{-1};
        int m_zenithLoc{-1};
        int m_horizonLoc{-1};
        int m_nightLoc{-1};
        int m_timeLoc{-1};
        int m_cameraLoc{-1};
        int m_keyDirectionLoc{-1};
        int m_keyColorLoc{-1};
        int m_cloudAmbientLoc{-1};
    };
}
