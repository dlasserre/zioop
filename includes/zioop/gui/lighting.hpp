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

    // Burnt ground where a monster fell.
    struct GroundMark {
        Vector3 position{};
        float radius{0.5f};
        float strength{0.0f}; // From 0 to 1: the grass is burnt and short.
        float heat{0.0f};     // Light that is left in it.
        bool storm{false};    // Branches of a lightning bolt instead of a round burn.
    };

    class Lighting {
    public:
        static constexpr int MaxMarks = 16;
        static constexpr int MaxPointLights = 64; // Same number as MAX_POINT_LIGHTS in the shaders.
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

        // The living ground: middle (x and z), radius, night.
        void setMagic(Vector4 zone);

        // The steps of the monsters, painted in a map. Place: its first corner (x and z) and its size.
        void setTrails(Texture2D map, Vector4 place, float time);

        void drawSky(const Camera3D &camera, float time) const;

        void beginShadowPass(Vector3 center, float radius);

        void endShadowPass();

        void beginColorPass();

        void endColorPass() const;

        // False when nothing of this sphere can appear in the picture of the current pass.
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

        // Between them, the shapes of rlBegin get the same light as the models. They must give their normals.
        void beginShapes() const;

        void endShapes() const;

        // Gives the same sun, shadows, lamps and fog to another shader.
        void shareWith(Shader shader) const;

        // Lets the next models move in the wind like the grass; 0 keeps them still.
        void setSway(float amount, float time) const;

        // Lets the next models swim like a fish: phase and width of the stroke, bend of the turn. All 0 to stop.
        void setSwim(Vector3 stroke) const;

        // Lets the next model beat like two wings: angle of the shoulder, curve of the outer part, where this part
        // begins and height of the shoulder. All 0 to stop.
        void setFlap(Vector4 wings) const;

        // 1 removes the shiny highlight of the next models, 0 brings it back.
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

        // Keeps the lamps that light something in the picture.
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
        std::array<Vector4, 4> m_sides{}; // Left, right, bottom and top planes of the current picture.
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
