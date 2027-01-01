#pragma once

#include <raylib.h>

#include "zioop/gui/render/lighting/ground_markings.hpp"
#include "zioop/gui/render/lighting/light_set.hpp"
#include "zioop/gui/render/lighting/point_light.hpp"
#include "zioop/gui/render/lighting/shadow_map.hpp"
#include "zioop/gui/render/lighting/sky.hpp"
#include "zioop/gui/render/lighting/view_frustum.hpp"
#include "zioop/gui/world/day_cycle.hpp"

import std;

namespace gui::render {
    class Lighting {
    public:
        enum class Pass { Shadow, Color };

        Lighting();

        ~Lighting();

        Lighting(const Lighting &) = delete;

        Lighting &operator=(const Lighting &) = delete;

        void setEnvironment(
            const world::DayCycle::Environment &environment,
            const Camera3D &camera,
            std::vector<PointLight> lights
        );

        void setMarks(std::vector<GroundMark> marks);

        void setMagic(Vector4 zone);

        void setTrails(Texture2D map, Vector4 place, float time);

        void drawSky(const Camera3D &camera, float time) const;

        void beginShadowPass(Vector3 center, float radius);

        void endShadowPass();

        void beginColorPass();

        void endColorPass() const;

        [[nodiscard]] bool sees(Vector3 center, float radius) const;

        [[nodiscard]] bool sees(const BoundingBox &bounds, const Matrix &transform) const;

        void drawModel(
            const Model &model,
            const Matrix &transform,
            Color tint = WHITE,
            std::span<const float> emissive = {},
            float emissiveScale = 1.0f
        ) const;

        void drawOutline(const Model &model, const Matrix &transform) const;

        void drawMesh(const Mesh &mesh, const Material &material, const Matrix &transform) const;

        void beginShapes() const;

        void endShapes() const;

        void shareWith(Shader shader) const;

        void setSway(float amount, float time) const;

        void setSwim(Vector3 stroke) const;

        void setFlap(Vector4 wings) const;

        void setMatte(float amount) const;

        void setGlow(Vector3 color) const;

        void setWaterHighlight(Vector2 band) const;

        [[nodiscard]] Pass pass() const {
            return m_pass;
        }

        [[nodiscard]] Shader shader() const {
            return m_lit;
        }

    private:
        void setEmissive(float value) const;

        [[nodiscard]] Shader passShader() const;

        Shader m_lit{};
        Shader m_depth{};
        Shader m_outline{};
        Sky m_sky;
        ShadowMap m_shadowMap;
        ViewFrustum m_frustum;
        LightSet m_lights;
        GroundMarkings m_ground;

        Pass m_pass{Pass::Color};
        world::DayCycle::Environment m_environment{};
        Vector3 m_viewPosition{};

        int m_outlinePixelLoc{-1};
        int m_emissiveLoc{-1};
        int m_glowLoc{-1};
        int m_waterHighlightLoc{-1};
        int m_swayLoc{-1};
        int m_swimLoc{-1};
        int m_depthSwimLoc{-1};
        int m_flapLoc{-1};
        int m_depthFlapLoc{-1};
        int m_matteLoc{-1};
        int m_timeLoc{-1};
    };
}
