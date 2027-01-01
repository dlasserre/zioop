#include "zioop/gui/render/lighting/lighting.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/lighting/shader_loader.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr int ShadowSlot = 11;

        void shareEnvironment(const Shader shader, const world::DayCycle::Environment &environment, const Vector3 eye) {
            const auto at = [&](const char *name) { return GetShaderLocation(shader, name); };
            SetVector(shader, at("viewPos"), eye);
            SetVector(shader, at("keyDirection"), environment.keyDirection);
            SetVector(shader, at("keyColor"), environment.keyColor);
            SetVector(shader, at("skyAmbient"), environment.skyAmbient);
            SetVector(shader, at("groundAmbient"), environment.groundAmbient);
            SetVector(shader, at("fogColor"), environment.horizonColor);
            SetFloat(shader, at("fogDensity"), environment.fogDensity);
            SetFloat(shader, at("shadowStrength"), environment.shadowStrength);
        }

        void shareShadows(const Shader shader, const Matrix &viewProjection) {
            constexpr int slot = ShadowSlot;
            constexpr int resolution = ShadowMap::Resolution;
            SetShaderValueMatrix(shader, GetShaderLocation(shader, "lightVP"), viewProjection);
            SetShaderValue(shader, GetShaderLocation(shader, "shadowMap"), &slot, SHADER_UNIFORM_INT);
            SetShaderValue(shader, GetShaderLocation(shader, "shadowMapResolution"), &resolution, SHADER_UNIFORM_INT);
        }

        Color tinted(const Color color, const Color tint) {
            return {
                static_cast<unsigned char>(color.r * tint.r / 255),
                static_cast<unsigned char>(color.g * tint.g / 255),
                static_cast<unsigned char>(color.b * tint.b / 255),
                static_cast<unsigned char>(color.a * tint.a / 255)
            };
        }
    }

    Lighting::Lighting()
        : m_lit(LoadLitShader()),
          m_depth(LoadShaderFiles("lit.vs", "depth.fs")),
          m_outline(LoadShaderFiles("outline.vs", "outline.fs")) {
        m_lit.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(m_lit, "viewPos");
        m_outlinePixelLoc = GetShaderLocation(m_outline, "pixelSize");
        m_emissiveLoc = GetShaderLocation(m_lit, "emissive");
        m_glowLoc = GetShaderLocation(m_lit, "glow");
        m_waterHighlightLoc = GetShaderLocation(m_lit, "waterHighlight");
        m_swayLoc = GetShaderLocation(m_lit, "sway");
        m_swimLoc = GetShaderLocation(m_lit, "swim");
        m_depthSwimLoc = GetShaderLocation(m_depth, "swim");
        m_flapLoc = GetShaderLocation(m_lit, "flap");
        m_depthFlapLoc = GetShaderLocation(m_depth, "flap");
        m_matteLoc = GetShaderLocation(m_lit, "matte");
        m_timeLoc = GetShaderLocation(m_lit, "time");
        setGlow({0.0f, 0.0f, 0.0f});
    }

    Lighting::~Lighting() {
        UnloadShader(m_depth);
        UnloadShader(m_outline);
        UnloadShader(m_lit);
    }

    void Lighting::setEnvironment(
        const world::DayCycle::Environment &environment,
        const Camera3D &camera,
        std::vector<PointLight> lights
    ) {
        m_environment = environment;
        m_viewPosition = camera.position;
        m_frustum.lookThrough(camera);
        m_lights.choose(std::move(lights), camera.position, m_frustum);
        shareEnvironment(m_lit, m_environment, m_viewPosition);
        m_lights.share(m_lit);
    }

    void Lighting::setMarks(std::vector<GroundMark> marks) {
        m_ground.setMarks(std::move(marks));
        m_ground.shareMarks(m_lit);
    }

    void Lighting::setMagic(const Vector4 zone) {
        m_ground.setMagic(zone);
        m_ground.shareTrails(m_lit);
    }

    void Lighting::setTrails(const Texture2D map, const Vector4 place, const float time) {
        m_ground.setTrails(map, place, time);
        m_ground.shareTrails(m_lit);
    }

    void Lighting::shareWith(const Shader shader) const {
        shareEnvironment(shader, m_environment, m_viewPosition);
        shareShadows(shader, m_shadowMap.viewProjection());
        m_lights.share(shader);
        m_ground.shareMarks(shader);
        m_ground.shareTrails(shader);
    }

    void Lighting::drawSky(const Camera3D &camera, const float time) const {
        m_sky.draw(m_environment, camera, time);
    }

    void Lighting::beginShadowPass(const Vector3 center, const float radius) {
        m_pass = Pass::Shadow;
        m_shadowMap.begin(center, radius, m_environment.keyDirection);
        m_frustum.lookThrough(m_shadowMap.viewProjection());
    }

    void Lighting::endShadowPass() {
        ShadowMap::end();
        m_pass = Pass::Color;
    }

    void Lighting::beginColorPass() {
        m_frustum.lookThrough(MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
        shareShadows(m_lit, m_shadowMap.viewProjection());
        rlActiveTextureSlot(ShadowSlot);
        rlEnableTexture(m_shadowMap.depth());
        rlActiveTextureSlot(GroundMarkings::TrailSlot);
        rlEnableTexture(m_ground.trailMap().id);
        rlActiveTextureSlot(0);
    }

    void Lighting::endColorPass() const {
        rlActiveTextureSlot(GroundMarkings::TrailSlot);
        rlDisableTexture();
        rlActiveTextureSlot(ShadowSlot);
        rlDisableTexture();
        rlActiveTextureSlot(0);
    }

    bool Lighting::sees(const Vector3 center, const float radius) const {
        return m_frustum.sees(center, radius);
    }

    bool Lighting::sees(const BoundingBox &bounds, const Matrix &transform) const {
        return m_frustum.sees(bounds, transform);
    }

    void Lighting::setMatte(const float amount) const {
        SetFloat(m_lit, m_matteLoc, amount);
    }

    void Lighting::setSway(const float amount, const float time) const {
        SetFloat(m_lit, m_swayLoc, amount);
        SetFloat(m_lit, m_timeLoc, time);
    }

    void Lighting::setSwim(const Vector3 stroke) const {
        SetShaderValue(m_lit, m_swimLoc, &stroke, SHADER_UNIFORM_VEC3);
        SetShaderValue(m_depth, m_depthSwimLoc, &stroke, SHADER_UNIFORM_VEC3);
    }

    void Lighting::setFlap(const Vector4 wings) const {
        SetShaderValue(m_lit, m_flapLoc, &wings, SHADER_UNIFORM_VEC4);
        SetShaderValue(m_depth, m_depthFlapLoc, &wings, SHADER_UNIFORM_VEC4);
    }

    void Lighting::setEmissive(const float value) const {
        if (m_pass == Pass::Color) {
            SetFloat(m_lit, m_emissiveLoc, value);
        }
    }

    void Lighting::setWaterHighlight(const Vector2 band) const {
        SetShaderValue(m_lit, m_waterHighlightLoc, &band, SHADER_UNIFORM_VEC2);
    }

    void Lighting::setGlow(const Vector3 color) const {
        SetVector(m_lit, m_glowLoc, color);
    }

    Shader Lighting::passShader() const {
        return m_pass == Pass::Shadow ? m_depth : m_lit;
    }

    void Lighting::drawMesh(const Mesh &mesh, const Material &material, const Matrix &transform) const {
        Material copy = material;
        copy.shader = passShader();
        setEmissive(0.0f);
        DrawMesh(mesh, copy, transform);
    }

    void Lighting::beginShapes() const {
        setEmissive(0.0f);
        BeginShaderMode(passShader());
    }

    void Lighting::endShapes() const {
        EndShaderMode();
    }

    void Lighting::drawOutline(const Model &model, const Matrix &transform) const {
        const Vector2 pixelSize{2.0f / std::max(1, GetScreenWidth()), 2.0f / std::max(1, GetScreenHeight())};
        SetShaderValue(m_outline, m_outlinePixelLoc, &pixelSize, SHADER_UNIFORM_VEC2);
        const Matrix world = MatrixMultiply(model.transform, transform);
        rlDrawRenderBatchActive();
        rlSetCullFace(RL_CULL_FACE_FRONT);
        for (int i = 0; i < model.meshCount; ++i) {
            Material material = model.materials[model.meshMaterial[i]];
            material.shader = m_outline;
            DrawMesh(model.meshes[i], material, world);
        }
        rlSetCullFace(RL_CULL_FACE_BACK);
    }

    void Lighting::drawModel(
        const Model &model,
        const Matrix &transform,
        const Color tint,
        const std::span<const float> emissive,
        const float emissiveScale
    ) const {
        const Matrix world = MatrixMultiply(model.transform, transform);
        const Shader shader = passShader();

        for (int i = 0; i < model.meshCount; ++i) {
            const int index = model.meshMaterial[i];
            Material material = model.materials[index];
            material.shader = shader;

            Color &diffuse = material.maps[MATERIAL_MAP_DIFFUSE].color;
            const Color original = diffuse;
            diffuse = tinted(original, tint);

            const Texture2D &texture = material.maps[MATERIAL_MAP_DIFFUSE].texture;
            const bool leaves = texture.id != rlGetTextureIdDefault() && texture.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
            if (leaves) {
                setMatte(2.0f);
            }
            setEmissive(static_cast<std::size_t>(index) < emissive.size() ? emissive[index] * emissiveScale : 0.0f);
            DrawMesh(model.meshes[i], material, world);
            if (leaves) {
                setMatte(0.0f);
            }
            diffuse = original;
        }
    }
}
