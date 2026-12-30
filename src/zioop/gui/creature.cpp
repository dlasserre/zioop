#include "zioop/gui/creature.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets.hpp"
#include "zioop/gui/terrain.hpp"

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

        enum class Part { Solid, Glass, Both };

        void drawWith(const Shader shader, const Model &model, const Matrix &transform, const Part part) {
            const Matrix world = MatrixMultiply(model.transform, transform);
            for (int i = 0; i < model.meshCount; ++i) {
                Material material = model.materials[model.meshMaterial[i]];
                const bool glass = material.maps[MATERIAL_MAP_ALBEDO].color.a < 255;
                if (part != Part::Both && glass != (part == Part::Glass)) {
                    continue;
                }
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
        m_skin = loadShader(vertex, version + melt + readShader("wounds.glsl") + readShader("pond_light.glsl") +
                                      readShader("creature.fs"), "skin");
        m_depth = loadShader(vertex, version + melt + readShader("creature_depth.fs"), "shadow");
        m_outline = loadShader(version + readShader("skin.glsl") + readShader("creature_outline.vs"),
                               readShader("outline.fs"), "outline");

        m_skin.locs[SHADER_LOC_MAP_ROUGHNESS] = GetShaderLocation(m_skin, "texture3");
        m_glowLoc = GetShaderLocation(m_skin, "glow");
        m_emberLoc = GetShaderLocation(m_skin, "ember");
        m_edgeLoc = GetShaderLocation(m_skin, "edgeColor");
        m_metalLoc = GetShaderLocation(m_skin, "metal");
        m_glassLoc = GetShaderLocation(m_skin, "glass");
        m_woundCountLoc = GetShaderLocation(m_skin, "woundCount");
        m_woundNeckLoc = GetShaderLocation(m_skin, "woundNeck");
        m_woundPlaceLoc = GetShaderLocation(m_skin, "woundPlace");
        m_woundAxisLoc = GetShaderLocation(m_skin, "woundAxis");
        m_woundStateLoc = GetShaderLocation(m_skin, "woundState");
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

    // The place of each mark only depends on its seed: somewhere on the chest or on the belly.
    void CreatureShader::setWounds(const assets::ModelRender &body, const std::span<const scene::Wound> wounds) const {
        const int count = static_cast<int>(std::min(wounds.size(), scene::Wound::Most));
        SetShaderValue(m_skin, m_woundCountLoc, &count, SHADER_UNIFORM_INT);
        if (count == 0) {
            return;
        }
        const float height = body.height / body.scale;
        const auto heightOf = [&](const std::string_view name, const float other) {
            const std::span bones{body.model.bones, static_cast<std::size_t>(body.model.boneCount)};
            const auto found = std::ranges::find_if(bones, [&](const BoneInfo &bone) { return name == bone.name; });
            return found == bones.end() ? other * height : body.model.bindPose[found - bones.begin()].translation.y;
        };
        const float back = heightOf("dos", 0.34f), neck = heightOf("cou", 0.56f);
        const Vector2 limit{neck + 0.05f * height, 0.06f * height};
        SetShaderValue(m_skin, m_woundNeckLoc, &limit, SHADER_UNIFORM_VEC2);

        std::array<Vector4, scene::Wound::Most> places{}, axes{}, states{};
        for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
            const scene::Wound &wound = wounds[i];
            const auto chance = [&](const unsigned number) { return hash01(wound.seed, 7, number); };
            const float level = static_cast<float>(std::clamp<std::size_t>(wound.level, 1, 4));
            // The blow comes from the front, more or less from the side.
            const float turn = (chance(1153) - 0.5f) * 2.0f;
            const Vector3 axis = Vector3Normalize({std::sin(turn), 0.05f + 0.35f * chance(1163), std::cos(turn)});
            const float up = Lerp(back, neck, 0.10f + 0.50f * chance(1151));
            const float closing = std::max(wound.closing, 0.0f) / scene::Wound::CloseDuration;
            const float appear = std::min(wound.age / 0.12f, 1.0f);
            const float open = appear * (1.0f - closing * closing);
            const float heat = std::exp(-wound.age / 1.7f) * (1.0f - closing);
            const float healing = wound.closing < 0.0f ? 0.0f : std::sin(PI * std::min(closing, 1.0f));
            places[i] = {0.0f, up, 0.0f, height * (0.095f + 0.015f * level)};
            axes[i] = {axis.x, axis.y, axis.z, static_cast<float>(wound.weapon)};
            states[i] = {open, heat, chance(1171), healing};
        }
        SetShaderValueV(m_skin, m_woundPlaceLoc, places.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(m_skin, m_woundAxisLoc, axes.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(m_skin, m_woundStateLoc, states.data(), SHADER_UNIFORM_VEC4, count);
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

    void CreatureShader::setBody(const assets::ModelRender &body, const Vector3 glow, const float ember, const Melt &melt,
                                 const bool glass) const {
        const float metal = body.forge.mouth >= 0 ? 1.0f : 0.0f; // Only the golem is made of metal.
        const float through = glass ? 1.0f : 0.0f;
        setMelt(m_skin, m_skinMelt, melt, body.height / body.scale);
        SetShaderValue(m_skin, m_glowLoc, &glow, SHADER_UNIFORM_VEC3);
        SetShaderValue(m_skin, m_emberLoc, &ember, SHADER_UNIFORM_FLOAT);
        SetShaderValue(m_skin, m_edgeLoc, &melt.edge, SHADER_UNIFORM_VEC3);
        SetShaderValue(m_skin, m_metalLoc, &metal, SHADER_UNIFORM_FLOAT);
        SetShaderValue(m_skin, m_glassLoc, &through, SHADER_UNIFORM_FLOAT);
    }

    void CreatureShader::draw(
        const Lighting &lighting,
        const assets::ModelRender &body,
        const Matrix &transform,
        const Vector3 glow,
        const float ember,
        const Melt &melt,
        const std::span<const scene::Wound> wounds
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
        if (lighting.pass() == Lighting::Pass::Shadow) {
            setMelt(m_depth, m_depthMelt, melt, body.height / body.scale);
            drawWith(m_depth, body.model, transform, Part::Both);
        } else {
            setBody(body, glow, ember, melt, false);
            setWounds(body, wounds);
            drawWith(m_skin, body.model, transform, Part::Solid);
        }
        if (!whole) {
            rlEnableBackfaceCulling();
        }
    }

    void CreatureShader::drawGlass(
        const Lighting &lighting,
        const assets::ModelRender &body,
        const Matrix &transform,
        const Vector3 glow,
        const float ember,
        const Melt &melt
    ) const {
        if (melt.presence <= 0.0f || lighting.pass() == Lighting::Pass::Shadow) {
            return;
        }
        setBody(body, glow, ember, melt, true);
        setWounds(body, {});
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        // The far side first, then the near side in front of it.
        for (const int hidden: {RL_CULL_FACE_FRONT, RL_CULL_FACE_BACK}) {
            rlSetCullFace(hidden);
            drawWith(m_skin, body.model, transform, Part::Glass);
        }
        rlEnableDepthMask();
    }

    void CreatureShader::drawOutline(const Model &model, const Matrix &transform) const {
        const Vector2 pixelSize{2.0f / std::max(1, GetScreenWidth()), 2.0f / std::max(1, GetScreenHeight())};
        SetShaderValue(m_outline, m_pixelSizeLoc, &pixelSize, SHADER_UNIFORM_VEC2);
        rlDrawRenderBatchActive();
        rlSetCullFace(RL_CULL_FACE_FRONT);
        drawWith(m_outline, model, transform, Part::Solid); // It would show through the glass.
        rlSetCullFace(RL_CULL_FACE_BACK);
    }
}
