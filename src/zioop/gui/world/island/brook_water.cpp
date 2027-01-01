#include "zioop/gui/world/island/brook_water.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/world/noise.hpp"
#include "zioop/gui/world/water_effects.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float WIDTH = 0.44f;
        constexpr float SPEED = 0.95f, GRAVITY = 5.0f, FALLING = 2.7f;
    }

    void BrookWater::load() {
        m_material = LoadMaterialDefault();
        m_shader = loadWaterShader("fall.fs");
        m_puff = loadPuff();
    }

    void BrookWater::unload() {
        clear();
        if (m_shader.id != 0) {
            UnloadMaterial(m_material);
            UnloadShader(m_shader);
            m_shader = {};
            UnloadTexture(m_puff);
        }
    }

    void BrookWater::clear() {
        if (m_mesh.vertexCount > 0) {
            UnloadMesh(m_mesh);
            m_mesh = {};
        }
    }

    void BrookWater::build(const Brook &brook) {
        const std::vector<Vector3> &points = brook.points();
        const Vector2 way = brook.out();
        constexpr int across = 9, drops = 90, sheets = 3;
        const int length = static_cast<int>(points.size());
        const int rows = length + sheets * drops;
        m_mesh.vertexCount = rows * across;
        m_mesh.triangleCount = (length - 1 + sheets * (drops - 1)) * (across - 1) * 2;
        const auto count = static_cast<unsigned>(m_mesh.vertexCount);
        m_mesh.vertices = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
        m_mesh.normals = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
        m_mesh.texcoords = static_cast<float *>(MemAlloc(count * 2 * sizeof(float)));
        m_mesh.colors = static_cast<unsigned char *>(MemAlloc(count * 4));
        m_mesh.indices = static_cast<unsigned short *>(MemAlloc(static_cast<unsigned>(m_mesh.triangleCount) * 3 * sizeof(unsigned short)));

        int row = 0, t = 0;
        const auto add = [&](const Vector3 middle, const Vector2 along, const float half, const Vector3 normal, const float sheet, const float seconds,
                             const float broken, const float alpha, const bool joined) {
            for (int i = 0; i < across; ++i) {
                const int v = row * across + i;
                const float side = static_cast<float>(i) / static_cast<float>(across - 1);
                const float off = (side * 2.0f - 1.0f) * half;
                std::ranges::copy(std::array{middle.x - along.y * off, middle.y, middle.z + along.x * off}, m_mesh.vertices + v * 3);
                std::ranges::copy(std::array{normal.x, normal.y, normal.z}, m_mesh.normals + v * 3);
                std::ranges::copy(std::array{sheet + 0.002f + side * 0.996f, 1.0f - seconds}, m_mesh.texcoords + v * 2);
                const auto byte = [](const float value) { return static_cast<unsigned char>(Clamp(value, 0.0f, 1.0f) * 255.0f); };
                std::ranges::copy(std::array<unsigned char, 4>{byte(broken), 0, 0, byte(alpha)}, m_mesh.colors + v * 4);
                if (joined && i + 1 < across) {
                    for (const int index: {v - across, v - across + 1, v, v - across + 1, v + 1, v}) {
                        m_mesh.indices[t++] = static_cast<unsigned short>(index);
                    }
                }
            }
            ++row;
        };

        float walked = 0.0f;
        for (int i = 0; i < length; ++i) {
            const Vector3 here = points[static_cast<std::size_t>(i)];
            const Vector3 last = points[static_cast<std::size_t>(std::max(i - 1, 0))], next = points[static_cast<std::size_t>(std::min(i + 1, length - 1))];
            walked += std::hypot(here.x - last.x, here.z - last.z);
            const float riffle = smoothClamped((valueNoise({walked * 0.9f, 0.5f, 3.0f}, 361) - 0.15f) / 0.5f);
            add({here.x, here.y + 0.015f, here.z}, Vector2Normalize({next.x - last.x, next.z - last.z}), WIDTH, {0.0f, 1.0f, 0.0f}, -1.0f, walked / SPEED,
                Lerp(0.10f + 0.30f * riffle, 0.60f, smoothClamped(1.0f - static_cast<float>(length - i) / 14.0f)), smoothClamped((walked - 0.5f) / 1.5f), i > 0);
        }
        const Vector3 lip = brook.lip();
        for (int sheet = 0; sheet < sheets; ++sheet) {
            const float speed = SPEED * std::array{1.0f, 1.28f, 0.78f}[static_cast<std::size_t>(sheet)];
            const float shift = std::array{0.0f, 0.10f, -0.12f}[static_cast<std::size_t>(sheet)];
            for (int i = 0; i < drops; ++i) {
                const float seconds = FALLING * static_cast<float>(i) / static_cast<float>(drops - 1);
                const float out = speed * seconds - 0.02f;
                const Vector3 middle{lip.x + way.x * out - way.y * shift, lip.y + 0.01f - GRAVITY * 0.5f * seconds * seconds, lip.z + way.y * out + way.x * shift};
                const Vector3 normal = Vector3Normalize({way.x * GRAVITY * seconds, speed, way.y * GRAVITY * seconds});
                add(middle, way, WIDTH * (0.86f + 0.42f * seconds * seconds * 0.5f), normal, static_cast<float>(sheet), walked / SPEED + seconds,
                    0.35f + 1.3f * seconds, 1.0f - smoothClamped((seconds - 1.2f) / (FALLING - 1.25f)), i > 0);
            }
        }
        UploadMesh(&m_mesh, false);
    }

    void BrookWater::draw(const render::Lighting &lighting, const float time) const {
        lighting.shareWith(m_shader);
        SetShaderValue(m_shader, GetShaderLocation(m_shader, "time"), &time, SHADER_UNIFORM_FLOAT);
        Material material = m_material;
        material.shader = m_shader;
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        DrawMesh(m_mesh, material, MatrixIdentity());
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
    }

    void BrookWater::drawMist(const Brook &brook, const Camera3D &camera, const float time, const float night) const {
        const Vector2 way = brook.out();
        const Vector3 lip = brook.lip();
        BeginBlendMode(BLEND_ALPHA);
        for (int i = 0; i < 90; ++i) {
            const float life = std::fmod(time * (0.16f + 0.06f * hash01(i, 1, 371)) + hash01(i, 2, 371), 1.0f);
            const float seconds = 0.7f + (FALLING - 0.5f) * life;
            const float out = SPEED * seconds + (hash01(i, 3, 371) - 0.5f) * (0.5f + 1.6f * life);
            const float side = (hash01(i, 4, 371) - 0.5f) * (0.7f + 2.0f * life);
            const Vector3 at{lip.x + way.x * out - way.y * side, lip.y - GRAVITY * 0.42f * seconds * seconds, lip.z + way.y * out + way.x * side};
            DrawBillboard(camera, m_puff, at, 0.4f + 1.9f * life, mistColor(night, 0.09f * std::sin(PI * life)));
        }
        EndBlendMode();
    }
}
