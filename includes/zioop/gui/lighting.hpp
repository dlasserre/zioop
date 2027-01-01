#pragma once

#include <raylib.h>


#include "zioop/gui/day_cycle.hpp"

import std;

namespace gui {
    struct PointLight {
        Vector3 position{};
        Vector3 color{};
        float radius{1.0f};
        bool priority{false};
    };

    struct GroundMark {
        Vector3 position{};
        float radius{0.5f};
        float strength{0.0f};
        float heat{0.0f};
        bool storm{false};
    };

    class Lighting {
    public:
        static constexpr int MaxMarks = 16;
        static constexpr int MaxPointLights = 64;
        static constexpr int ShadowMapResolution = 4096;

        enum class Pass { Shadow, Color };

        Lighting();

        ~Lighting();

        Lighting(const Lighting &) = delete;

        Lighting &operator=(const Lighting &) = delete;

        void setEnvironment(
            const DayCycle::Environment &environment,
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
        static constexpr int ShadowSlot = 11;
        static constexpr int TrailSlot = 12;

        void setEmissive(float value) const;

        void shareMarks(Shader shader) const;

        void shareMagic(Shader shader) const;

        void lookThrough(const Matrix &viewProjection);

        void chooseLights(std::vector<PointLight> &lights, const Camera3D &camera);

        Shader m_lit{};
        Shader m_depth{};
        Shader m_outline{};
        int m_outlinePixelLoc{-1};
        Shader m_sky{};
        RenderTexture2D m_shadowMap{};

        Pass m_pass{Pass::Color};
        DayCycle::Environment m_environment{};
        Matrix m_lightViewProjection{};
        std::array<Vector4, 4> m_sides{};
        Vector3 m_viewPosition{};
        std::vector<PointLight> m_lights;
        std::vector<GroundMark> m_marks;
        Vector4 m_magicZone{};
        Texture2D m_trailMap{};
        Vector4 m_trailPlace{};
        float m_trailTime{0.0f};

        int m_viewPositionLoc{-1};
        int m_keyDirectionLoc{-1};
        int m_keyColorLoc{-1};
        int m_skyAmbientLoc{-1};
        int m_groundAmbientLoc{-1};
        int m_fogColorLoc{-1};
        int m_fogDensityLoc{-1};
        int m_emissiveLoc{-1};
        int m_glowLoc{-1};
        int m_swayLoc{-1};
        int m_swimLoc{-1};
        int m_depthSwimLoc{-1};
        int m_flapLoc{-1};
        int m_depthFlapLoc{-1};
        int m_matteLoc{-1};
        int m_timeLoc{-1};
        int m_waterHighlightLoc{-1};
        int m_lightViewProjectionLoc{-1};
        int m_shadowMapLoc{-1};
        int m_shadowStrengthLoc{-1};
        int m_pointCountLoc{-1};
        int m_pointPositionLoc{-1};
        int m_pointColorLoc{-1};
        int m_pointRadiusLoc{-1};

        int m_skyResolutionLoc{-1};
        int m_skyForwardLoc{-1};
        int m_skyRightLoc{-1};
        int m_skyUpLoc{-1};
        int m_skyTanHalfFovLoc{-1};
        int m_skySunDirectionLoc{-1};
        int m_skySunColorLoc{-1};
        int m_skyZenithLoc{-1};
        int m_skyHorizonLoc{-1};
        int m_skyNightLoc{-1};
        int m_skyTimeLoc{-1};
        int m_skyCameraLoc{-1};
        int m_skyKeyDirectionLoc{-1};
        int m_skyKeyColorLoc{-1};
        int m_skyCloudAmbientLoc{-1};
    };
}
