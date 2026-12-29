#include "zioop/gui/creature.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets.hpp"

import std;


namespace gui {
    namespace {
        std::string readShader(const std::string_view name) {
            const auto path = assetPath(std::format("shaders/{}", name));
            std::ifstream file(path);
            if (!file) {
                throw std::runtime_error("Missing shader " + path);
            }
            return {std::istreambuf_iterator<char>(file), {}};
        }

        Shader loadShader(const std::string &vertex, const std::string &fragment, const char *name) {
            const Shader shader = LoadShaderFromMemory(vertex.c_str(), fragment.c_str());
            // When the compilation fails, raylib gives back its default shader, which knows nothing about bones.
            if (!IsShaderValid(shader) || shader.locs[SHADER_LOC_BONE_MATRICES] < 0) {
                throw std::runtime_error(std::format("Unable to load the {} shader of the creatures", name));
            }
            return shader;
        }

        Matrix mix(const Matrix &from, const Matrix &to, const float share) {
            auto values = std::bit_cast<std::array<float, 16>>(from);
            const auto others = std::bit_cast<std::array<float, 16>>(to);
            for (std::size_t i = 0; i < values.size(); ++i) {
                values[i] += (others[i] - values[i]) * share;
            }
            return std::bit_cast<Matrix>(values);
        }

        void drawWith(const Shader shader, const Model &model, const Matrix &transform) {
            const Matrix world = MatrixMultiply(model.transform, transform);
            for (int i = 0; i < model.meshCount; ++i) {
                Material material = model.materials[model.meshMaterial[i]];
                material.shader = shader;
                DrawMesh(model.meshes[i], material, world);
            }
        }
    }

    CreatureShader::CreatureShader() {
        // GLSL has no #include: the shared texts are simply put in front of each shader.
        const std::string version = "#version 330\n";
        const std::string melt = readShader("melt.glsl");
        const std::string vertex = version + readShader("skin.glsl") + melt + readShader("creature.vs");
        m_skin = loadShader(vertex, version + melt + readShader("pond_light.glsl") + readShader("creature.fs"), "skin");
        m_depth = loadShader(vertex, version + melt + readShader("creature_depth.fs"), "shadow");
        m_outline = loadShader(version + readShader("skin.glsl") + readShader("creature_outline.vs"),
                               readShader("outline.fs"), "outline");

        m_skin.locs[SHADER_LOC_MAP_ROUGHNESS] = GetShaderLocation(m_skin, "texture3");
        m_glowLoc = GetShaderLocation(m_skin, "glow");
        m_emberLoc = GetShaderLocation(m_skin, "ember");
        m_edgeLoc = GetShaderLocation(m_skin, "edgeColor");
        m_skinMelt = findMelt(m_skin);
        m_depthMelt = findMelt(m_depth);
        m_pixelSizeLoc = GetShaderLocation(m_outline, "pixelSize");
    }

    CreatureShader::~CreatureShader() {
        UnloadShader(m_outline);
        UnloadShader(m_depth);
        UnloadShader(m_skin);
    }

    CreatureShader::MeltLocations CreatureShader::findMelt(const Shader shader) {
        const auto at = [&](const char *name) { return GetShaderLocation(shader, name); };
        return {.presence = at("presence"), .rise = at("rise"), .shards = at("shards"), .height = at("restHeight")};
    }

    void CreatureShader::setMelt(const Shader shader, const MeltLocations &locations, const Melt &melt, const float height) {
        const auto set = [&](const int location, const float value) {
            SetShaderValue(shader, location, &value, SHADER_UNIFORM_FLOAT);
        };
        set(locations.presence, melt.presence);
        set(locations.rise, melt.rise);
        set(locations.shards, melt.shards ? 1.0f : 0.0f);
        set(locations.height, height);
    }

    void CreatureShader::prepare(const Lighting &lighting) const {
        lighting.shareWith(m_skin);
    }

    void CreatureShader::setPose(const assets::ModelRender &body, const Pose &pose) const {
        if (pose.animation < 0) {
            return;
        }
        const Model &model = body.model;
        if (pose.previousAnimation < 0 || pose.previousShare <= 0.0f) {
            UpdateModelAnimationBones(model, body.animations[pose.animation], pose.frame);
            return;
        }

        UpdateModelAnimationBones(model, body.animations[pose.previousAnimation], pose.previousFrame);
        std::vector<Matrix> previous;
        for (int i = 0; i < model.meshCount; ++i) {
            const Mesh &mesh = model.meshes[i];
            previous.append_range(std::span{mesh.boneMatrices, static_cast<std::size_t>(mesh.boneCount)});
        }

        UpdateModelAnimationBones(model, body.animations[pose.animation], pose.frame);
        std::size_t next = 0;
        for (int i = 0; i < model.meshCount; ++i) {
            const Mesh &mesh = model.meshes[i];
            for (Matrix &bone: std::span{mesh.boneMatrices, static_cast<std::size_t>(mesh.boneCount)}) {
                bone = mix(bone, previous[next++], pose.previousShare);
            }
        }
    }

    void CreatureShader::draw(
        const Lighting &lighting,
        const assets::ModelRender &body,
        const Matrix &transform,
        const Vector3 glow,
        const float ember,
        const Melt &melt
    ) const {
        if (melt.presence <= 0.0f) {
            return;
        }
        // While the body has holes, the inside of its skin shows too.
        const bool whole = melt.presence >= 1.0f;
        if (!whole) {
            rlDrawRenderBatchActive();
            rlDisableBackfaceCulling();
        }
        const bool shadow = lighting.pass() == Lighting::Pass::Shadow;
        const Shader shader = shadow ? m_depth : m_skin;
        setMelt(shader, shadow ? m_depthMelt : m_skinMelt, melt, body.height / body.scale);
        if (!shadow) {
            SetShaderValue(m_skin, m_glowLoc, &glow, SHADER_UNIFORM_VEC3);
            SetShaderValue(m_skin, m_emberLoc, &ember, SHADER_UNIFORM_FLOAT);
            SetShaderValue(m_skin, m_edgeLoc, &melt.edge, SHADER_UNIFORM_VEC3);
        }
        drawWith(shader, body.model, transform);
        if (!whole) {
            rlEnableBackfaceCulling();
        }
    }

    void CreatureShader::drawOutline(const Model &model, const Matrix &transform) const {
        const Vector2 pixelSize{2.0f / std::max(1, GetScreenWidth()), 2.0f / std::max(1, GetScreenHeight())};
        SetShaderValue(m_outline, m_pixelSizeLoc, &pixelSize, SHADER_UNIFORM_VEC2);
        rlDrawRenderBatchActive();
        rlSetCullFace(RL_CULL_FACE_FRONT);
        drawWith(m_outline, model, transform);
        rlSetCullFace(RL_CULL_FACE_BACK);
    }
}
