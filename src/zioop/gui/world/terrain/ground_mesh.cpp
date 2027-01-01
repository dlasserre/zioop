#include "zioop/gui/world/terrain/ground_mesh.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        Mesh allocateMesh(const int vertices, const int triangles) {
            Mesh mesh{};
            mesh.vertexCount = vertices;
            mesh.triangleCount = triangles;
            const auto count = static_cast<unsigned>(vertices);
            mesh.vertices = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
            mesh.normals = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
            mesh.texcoords = static_cast<float *>(MemAlloc(count * 2 * sizeof(float)));
            mesh.colors = static_cast<unsigned char *>(MemAlloc(count * 4));
            mesh.indices = static_cast<unsigned short *>(
                MemAlloc(static_cast<unsigned>(triangles) * 3 * sizeof(unsigned short)));
            return mesh;
        }

        Color tintAt(const Ground &ground, const float x, const float z, const float height, const Vector3 normal) {
            const float soot = 1.0f - 0.45f * Ground::hearthAt(x, z);
            const float variation = soot * (0.88f + 0.2f * fbm(x * 0.6f + 31.0f, z * 0.6f + 31.0f));
            const float bare = Ground::bareness(height, normal);
            const float meadow = ground.meadowAt(x, z, bare);

            const Vector3 dirt{235.0f, 240.0f, 220.0f};
            const Vector3 meadowShade{58.0f, 112.0f, 40.0f}, lawnShade{112.0f, 200.0f, 66.0f};
            const Vector3 grass = Vector3Lerp(lawnShade, meadowShade, Clamp(ground.outsideDistance(x, z) / 1.2f, 0.0f, 1.0f));
            const Vector3 damp{120.0f, 250.0f, 200.0f};
            const Vector3 earth = Vector3Lerp(dirt, damp, std::max(ground.pond().basin().moss(x, z), 0.75f * smooth(Clamp(1.4f - ground.island().brook().distance(x, z), 0.0f, 1.0f))));
            const Vector3 tint = Vector3Scale(Vector3Lerp(earth, grass, std::min(meadow * 1.3f, 1.0f)), variation);

            return {
                static_cast<unsigned char>(Clamp(tint.x * Lerp(1.0f, 0.85f, bare), 0.0f, 255.0f)),
                static_cast<unsigned char>(Clamp(tint.y * Lerp(1.0f, 0.75f, bare), 0.0f, 255.0f)),
                static_cast<unsigned char>(Clamp(tint.z * Lerp(1.0f, 0.70f, bare), 0.0f, 255.0f)),
                255
            };
        }
    }

    Mesh buildGroundChunk(const Ground &ground, const int cx0, const int cz0, const int cellsX, const int cellsZ) {
        const int quadsX = cellsX * Ground::RESOLUTION;
        const int quadsZ = cellsZ * Ground::RESOLUTION;
        const int vx = quadsX + 1;
        const int vz = quadsZ + 1;

        Mesh mesh = allocateMesh(vx * vz, quadsX * quadsZ * 2);

        const float originX = static_cast<float>(cx0) - 0.5f;
        const float originZ = static_cast<float>(cz0) - 0.5f;
        constexpr float step = 1.0f / Ground::RESOLUTION;

        for (int j = 0; j < vz; ++j) {
            for (int i = 0; i < vx; ++i) {
                const int idx = j * vx + i;
                const auto [x, z] = ground.island().outline().hold(originX + static_cast<float>(i) * step, originZ + static_cast<float>(j) * step);
                const float y = ground.heightAt(x, z);

                std::ranges::copy(std::array{x, y, z}, mesh.vertices + idx * 3);
                const Vector3 n = ground.normalAt(x, z);
                std::ranges::copy(std::array{n.x, n.y, n.z}, mesh.normals + idx * 3);
                std::ranges::copy(std::array{x + 0.5f, z + 0.5f}, mesh.texcoords + idx * 2);
                const Color tint = tintAt(ground, x, z, y, n);
                std::ranges::copy(std::array{tint.r, tint.g, tint.b, tint.a}, mesh.colors + idx * 4);
            }
        }

        int t = 0;
        for (int j = 0; j < quadsZ; ++j) {
            for (int i = 0; i < quadsX; ++i) {
                const float quadX = originX + (static_cast<float>(i) + 0.5f) * step, quadZ = originZ + (static_cast<float>(j) + 0.5f) * step;
                if (ground.island().outline().inside(quadX, quadZ) < -2.0f * step) {
                    continue;
                }
                const auto a = static_cast<unsigned short>(j * vx + i);
                const auto b = static_cast<unsigned short>(a + 1);
                const auto c = static_cast<unsigned short>(a + vx);
                const auto d = static_cast<unsigned short>(c + 1);

                mesh.indices[t++] = a; mesh.indices[t++] = c; mesh.indices[t++] = b;
                mesh.indices[t++] = b; mesh.indices[t++] = c; mesh.indices[t++] = d;
            }
        }

        mesh.triangleCount = t / 3;
        UploadMesh(&mesh, false);
        return mesh;
    }

    Mesh buildIsletMesh(const Islet &islet) {
        constexpr int columns = 128, rings = 40;
        Mesh mesh = allocateMesh((columns + 1) * (rings + 1), columns * rings * 2);
        int t = 0;
        for (int j = 0; j <= rings; ++j) {
            for (int i = 0; i <= columns; ++i) {
                const int v = j * (columns + 1) + i;
                const float angle = static_cast<float>(i % columns) / columns * 2.0f * PI;
                const float r = islet.edgeAt(angle) * static_cast<float>(j) / rings;
                const float x = std::cos(angle) * r, z = std::sin(angle) * r;
                constexpr float e = 0.05f;
                const Vector3 n = Vector3Normalize({islet.topAt(x - e, z) - islet.topAt(x + e, z), 2.0f * e,
                                                    islet.topAt(x, z - e) - islet.topAt(x, z + e)});
                std::ranges::copy(std::array{islet.position.x + x, islet.topAt(x, z), islet.position.z + z}, mesh.vertices + v * 3);
                std::ranges::copy(std::array{n.x, n.y, n.z}, mesh.normals + v * 3);
                std::ranges::copy(std::array{x + 0.5f, z + 0.5f}, mesh.texcoords + v * 2);
                std::ranges::copy(std::array<unsigned char, 4>{54, 104, 38, 255}, mesh.colors + v * 4);
                if (i < columns && j < rings) {
                    for (const int index: {v, v + 1, v + columns + 1, v + 1, v + columns + 2, v + columns + 1}) {
                        mesh.indices[t++] = static_cast<unsigned short>(index);
                    }
                }
            }
        }
        UploadMesh(&mesh, false);
        return mesh;
    }
}
