#include "zioop/gui/fountain.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/terrain.hpp"
#include "zioop/gui/water_effects.hpp"

import std;

namespace gui {
    namespace {
        constexpr float MODEL_SCALE = 0.1f; // From the units of Blender to cells.
        constexpr float SIZE = 1.0f;        // Of the whole fountain.
        constexpr float ANGLE = 45.0f * DEG2RAD; // One of the lions looks at the usual place of the camera.
        constexpr float TOP = 0.825f; // Of the pine cone.

        // Where the streams fall: how many, how far from the middle, on which basin, how strongly.
        struct Landing {
            int count;
            float radius;
            float level;
            float strength;
        };
        constexpr std::array<Landing, 3> LANDINGS{{{8, 0.257f, 0.162f, 0.9f}, {4, 0.194f, 0.162f, 1.0f}, {8, 0.143f, 0.522f, 0.55f}}};
    }

    const std::array<Fountain::Basin, 3> Fountain::BASINS{{
        {0.162f, 0.300f, 0.130f, 0.104f, 0.0f},
        {0.522f, 0.190f, 0.030f, 0.060f, 0.035f},
        {0.720f, 0.101f, 0.020f, 0.036f, 0.035f}
    }};

    // The texture coordinates hold the position in the basin.
    Mesh Fountain::makeDisc(const Basin &basin) {
        constexpr int sides = 96, rings = 2;
        Mesh mesh{};
        mesh.vertexCount = (sides + 1) * rings;
        mesh.triangleCount = sides * 2;
        mesh.vertices = static_cast<float *>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
        mesh.normals = static_cast<float *>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
        mesh.texcoords = static_cast<float *>(MemAlloc(mesh.vertexCount * 2 * sizeof(float)));
        mesh.indices = static_cast<unsigned short *>(MemAlloc(mesh.triangleCount * 3 * sizeof(unsigned short)));
        int v = 0;
        for (int i = 0; i <= sides; ++i) {
            const float angle = static_cast<float>(i) / static_cast<float>(sides) * 2.0f * PI;
            const float edge = basin.radius * (1.0f + basin.lobes * std::cos(8.0f * angle));
            for (const float radius: {0.012f, edge}) {
                const float x = std::cos(angle) * radius, z = std::sin(angle) * radius;
                std::ranges::copy(std::array{x, basin.level, z}, mesh.vertices + v * 3);
                std::ranges::copy(std::array{0.0f, 1.0f, 0.0f}, mesh.normals + v * 3);
                std::ranges::copy(std::array{x, z}, mesh.texcoords + v * 2);
                ++v;
            }
        }
        int t = 0;
        for (int i = 0; i < sides; ++i) {
            const int inner = i * 2, outer = inner + 1, nextInner = inner + 2, nextOuter = inner + 3;
            for (const int index: {inner, nextInner, outer, outer, nextInner, nextOuter}) {
                mesh.indices[t++] = static_cast<unsigned short>(index);
            }
        }
        UploadMesh(&mesh, false);
        return mesh;
    }

    void Fountain::load(const std::function<void()> &loaded) {
        m_stone = loadModel("fontaine/Fontaine.glb");
        loaded();
        m_streams = LoadModel(assetPath("fontaine/Fontaine_eau.glb").c_str());
        loaded();
        m_mosaic = LoadTexture(assetPath("fontaine/Mosaique.jpg").c_str());
        if (m_streams.meshCount == 0 || m_mosaic.id == 0) {
            throw std::runtime_error("Unable to load the fountain");
        }
        GenTextureMipmaps(&m_mosaic);
        SetTextureFilter(m_mosaic, TEXTURE_FILTER_ANISOTROPIC_16X);
        SetTextureWrap(m_mosaic, TEXTURE_WRAP_CLAMP);
        loaded();
        std::ranges::transform(BASINS, m_discs.begin(), makeDisc);
        m_puff = loadPuff();
        m_material = LoadMaterialDefault();

        m_basinShader = loadWaterShader("basin.fs");
        m_basinTimeLoc = GetShaderLocation(m_basinShader, "time");
        m_basinLoc = GetShaderLocation(m_basinShader, "basin");
        m_basinNumberLoc = GetShaderLocation(m_basinShader, "number");
        m_basinTurnLoc = GetShaderLocation(m_basinShader, "turn");
        m_streamShader = loadWaterShader("fall.fs");
        m_streamTimeLoc = GetShaderLocation(m_streamShader, "time");
        m_streamShadowLoc = GetShaderLocation(m_streamShader, "shadowStrength");
    }

    void Fountain::unload() {
        remove();
        unloadModel(m_stone);
        UnloadModel(m_streams);
        for (const Mesh &disc: m_discs) {
            UnloadMesh(disc);
        }
        UnloadTexture(m_mosaic);
        UnloadTexture(m_puff);
        UnloadShader(m_basinShader);
        UnloadShader(m_streamShader);
        UnloadMaterial(m_material);
    }

    void Fountain::place(const Vector3 position) {
        m_position = position;
        m_transform = MatrixMultiply(MatrixMultiply(MatrixScale(SIZE, SIZE, SIZE), MatrixRotateY(ANGLE)),
                                     MatrixTranslate(position.x, position.y, position.z));
        m_placed = true;
    }

    Vector3 Fountain::toWorld(const float radius, const float angle, const float height) const {
        return Vector3Transform({std::cos(angle) * radius, height, std::sin(angle) * radius}, m_transform);
    }

    void Fountain::draw(const Lighting &lighting, const Camera3D &camera, const float time) const {
        if (!m_placed) {
            return;
        }
        // The lights are the same for the streams, which come later. They stand above everything: no shadow for them.
        lighting.shareWith(m_streamShader);
        constexpr float noShadow = 0.0f;
        SetShaderValue(m_streamShader, m_streamShadowLoc, &noShadow, SHADER_UNIFORM_FLOAT);

        const Matrix model = MatrixMultiply(MatrixScale(MODEL_SCALE, MODEL_SCALE, MODEL_SCALE), m_transform);
        if (!lighting.sees(m_stone.bounds, model)) {
            return;
        }
        // Everyone looks at it: the light version is only for the far views.
        const bool close = Vector3Distance(m_position, camera.position) < 20.0f;
        lighting.drawModel(close ? m_stone.model : m_stone.at(std::numeric_limits<float>::max()), model);

        lighting.shareWith(m_basinShader);
        SetShaderValue(m_basinShader, m_basinTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        const Vector2 turn{std::sin(ANGLE), std::cos(ANGLE)};
        SetShaderValue(m_basinShader, m_basinTurnLoc, &turn, SHADER_UNIFORM_VEC2);
        Material material = m_material;
        std::array<MaterialMap, 12> maps{};
        maps[MATERIAL_MAP_DIFFUSE] = {m_mosaic, WHITE, 0.0f};
        material.maps = maps.data();
        material.shader = m_basinShader;
        for (int i = 0; i < static_cast<int>(BASINS.size()); ++i) {
            const auto &basin = BASINS[static_cast<std::size_t>(i)];
            const Vector4 shape{basin.radius, basin.depth, basin.pillar, basin.lobes};
            SetShaderValue(m_basinShader, m_basinLoc, &shape, SHADER_UNIFORM_VEC4);
            SetShaderValue(m_basinShader, m_basinNumberLoc, &i, SHADER_UNIFORM_INT);
            DrawMesh(m_discs[static_cast<std::size_t>(i)], material, m_transform);
        }
    }

    void Fountain::drawShadowCasters(const Lighting &lighting) const {
        if (m_placed) {
            const Matrix model = MatrixMultiply(MatrixScale(MODEL_SCALE, MODEL_SCALE, MODEL_SCALE), m_transform);
            lighting.drawModel(m_stone.at(std::numeric_limits<float>::max()), model);
        }
    }

    void Fountain::drawStreams(const Camera3D &camera, const float time, const float night) const {
        if (!m_placed) {
            return;
        }
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        SetShaderValue(m_streamShader, m_streamTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        const Matrix model = MatrixMultiply(MatrixScale(MODEL_SCALE, MODEL_SCALE, MODEL_SCALE), m_transform);
        for (int i = 0; i < m_streams.meshCount; ++i) {
            Material material = m_streams.materials[m_streams.meshMaterial[i]];
            material.shader = m_streamShader;
            DrawMesh(m_streams.meshes[i], material, model);
        }

        BeginBlendMode(BLEND_ALPHA);
        int seed = 0;
        for (const auto &[count, radius, level, strength]: LANDINGS) {
            for (int i = 0; i < count; ++i) {
                const float angle = static_cast<float>(i) / static_cast<float>(count) * 2.0f * PI;
                for (int k = 0; k < 11; ++k, ++seed) {
                    // Each drop jumps, falls back, and starts again elsewhere.
                    const float clock = time * (2.6f + 1.6f * hash01(seed, 1, 73)) + hash01(seed, 2, 73);
                    const float life = clock - std::floor(clock);
                    const int turn = static_cast<int>(clock);
                    const float away = hash01(seed, turn, 79) * 2.0f * PI;
                    const float speed = (0.012f + 0.034f * hash01(seed, turn, 83)) * strength * life;
                    const float rise = (0.018f + 0.060f * hash01(seed, turn, 89)) * strength;
                    Vector3 at = toWorld(radius, angle, level + rise * 4.0f * life * (1.0f - life));
                    at.x += std::cos(away) * speed;
                    at.z += std::sin(away) * speed;
                    DrawBillboard(camera, m_puff, at, 0.006f + 0.007f * hash01(seed, turn, 101), mistColor(night, 0.9f * (1.0f - life * life)));
                }
                // A little spray above the water.
                const float life = std::fmod(time * 0.7f + hash01(seed, 3, 73), 1.0f);
                DrawBillboard(camera, m_puff, toWorld(radius, angle, level + 0.012f + 0.045f * life), (0.045f + 0.06f * life) * strength,
                              mistColor(night, 0.20f * std::sin(PI * life)));
            }
        }
        // The spring, at the top.
        for (int k = 0; k < 26; ++k, ++seed) {
            const float clock = time * (1.9f + 0.8f * hash01(seed, 1, 73)) + hash01(seed, 2, 73);
            const float life = clock - std::floor(clock);
            const int turn = static_cast<int>(clock);
            const float rise = 0.030f + 0.055f * hash01(seed, turn, 89);
            const float drop = TOP + rise * 4.0f * life * (1.0f - life) - 0.05f * life * life;
            DrawBillboard(camera, m_puff, toWorld((0.004f + 0.050f * hash01(seed, turn, 83)) * life, hash01(seed, turn, 79) * 2.0f * PI, drop),
                          0.007f + 0.008f * hash01(seed, turn, 101), mistColor(night, 0.9f * (1.0f - 0.6f * life)));
        }
        EndBlendMode();
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
    }

    void Fountain::collectLights(std::vector<PointLight> &lights, const float time, const float night) const {
        if (!m_placed || night <= 0.01f) {
            return;
        }
        const float breath = 0.92f + 0.08f * std::sin(time * 0.8f);
        lights.push_back({
            .position = Vector3Add(m_position, {0.0f, 0.42f, 0.0f}),
            .color = Vector3Scale({0.16f, 0.62f, 0.66f}, 0.85f * night * breath),
            .radius = 1.7f
        });
    }
}
