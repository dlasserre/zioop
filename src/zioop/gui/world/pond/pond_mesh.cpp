#include "zioop/gui/world/pond/pond_mesh.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float STREAM_STEP = 22.0f;

        struct Vertex {
            Vector3 position, normal;
            Vector2 coords;
        };

        template<typename Point>
        Mesh grid(const Vector2 low, const Vector2 high, const float step, const Point &point) {
            const int nx = static_cast<int>(std::ceil((high.x - low.x) / step)) + 1;
            const int nz = static_cast<int>(std::ceil((high.y - low.y) / step)) + 1;
            Mesh mesh{};
            mesh.vertexCount = nx * nz;
            mesh.triangleCount = (nx - 1) * (nz - 1) * 2;
            mesh.vertices = static_cast<float *>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
            mesh.normals = static_cast<float *>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
            mesh.texcoords = static_cast<float *>(MemAlloc(mesh.vertexCount * 2 * sizeof(float)));
            mesh.indices = static_cast<unsigned short *>(MemAlloc(mesh.triangleCount * 3 * sizeof(unsigned short)));
            for (int j = 0; j < nz; ++j) {
                for (int i = 0; i < nx; ++i) {
                    const auto [position, normal, coords] = point(low.x + static_cast<float>(i) * step, low.y + static_cast<float>(j) * step);
                    const int v = j * nx + i;
                    std::ranges::copy(std::array{position.x, position.y, position.z}, mesh.vertices + v * 3);
                    std::ranges::copy(std::array{normal.x, normal.y, normal.z}, mesh.normals + v * 3);
                    std::ranges::copy(std::array{coords.x, coords.y}, mesh.texcoords + v * 2);
                }
            }
            int t = 0;
            for (int j = 0; j + 1 < nz; ++j) {
                for (int i = 0; i + 1 < nx; ++i) {
                    const int a = j * nx + i, b = a + 1, c = a + nx, d = c + 1;
                    for (const int index: {a, c, b, b, c, d}) {
                        mesh.indices[t++] = static_cast<unsigned short>(index);
                    }
                }
            }
            UploadMesh(&mesh, false);
            return mesh;
        }
    }

    PondMeshes buildPondMeshes(
        const PondBasin &basin,
        const PondBasin::Heights &ground,
        const std::vector<Vector3> &stream,
        const PondBasin::Heights &brook
    ) {
        const Vector2 low{PondBasin::CENTER.x - PondBasin::HALF.x - 0.75f, PondBasin::CENTER.y - PondBasin::HALF.y - 0.4f};
        const Vector2 high{PondBasin::CENTER.x + PondBasin::HALF.x + 0.75f, PondBasin::CENTER.y + PondBasin::HALF.y + 0.75f};

        const auto shoreOf = [&](const Vector2 p, const float half) { return std::min(basin.shoreAt(basin.toLocal(p.x, p.y)), brook(p.x, p.y) - half); };
        const auto pebbles = [&](const Vector2 at) {
            constexpr float e = 0.05f;
            const auto [x, z] = basin.toLocal(at.x, at.y);
            const Vector3 p{at.x, ground(at.x, at.y), at.y};
            const float shore = shoreOf(at, 0.62f);
            const float edge = 0.16f + 0.22f * valueNoise(x * 3.1f + 9.0f, z * 3.1f + 9.0f, 59);
            const float rise = 0.016f - 0.09f * smoothClamped((shore - edge) / 0.25f) - 0.25f * smoothClamped(basin.hillAt({x, z}) * 25.0f);
            const Vector3 normal = Vector3Normalize({ground(p.x - e, p.z) - ground(p.x + e, p.z), 2.0f * e, ground(p.x, p.z - e) - ground(p.x, p.z + e)});
            return Vertex{{p.x, p.y + rise, p.z}, normal, {x * 0.62f, z * 0.62f}};
        };
        const auto water = [&](const Vector2 at, const float level) {
            const float inside = -shoreOf(at, 0.50f);
            return Vertex{{at.x, level, at.y}, {0.0f, 1.0f, 0.0f}, {std::min(level - ground(at.x, at.y), inside), inside}};
        };
        PondMeshes meshes;
        meshes.bed[0] = grid(low, high, 0.05f, [&](const float x, const float z) { return pebbles(basin.toWorld(x, z)); });
        meshes.surface[0] = grid(low, high, 0.09f, [&](const float x, const float z) { return water(basin.toWorld(x, z), basin.level()); });

        const auto beside = [&](const float along, const float side) {
            const float last = static_cast<float>(stream.size() - 1), place = std::min(along * STREAM_STEP, last);
            const auto point = [&](const float i) { return stream[static_cast<std::size_t>(Clamp(i, 0.0f, last))]; };
            const Vector3 here = Vector3Lerp(point(place), point(place + 1.0f), place - std::floor(place));
            const Vector3 way = Vector3Normalize(Vector3Subtract(point(place + 4.0f), point(place - 4.0f)));
            return Vector3{here.x - way.z * side, here.y, here.z + way.x * side};
        };
        const Vector2 start{0.0f, -0.95f}, end{static_cast<float>(stream.size() - 1) / STREAM_STEP, 0.95f};
        meshes.bed[1] = grid(start, end, 0.06f, [&](const float along, const float side) {
            const Vector3 p = beside(along, side);
            return pebbles({p.x, p.z});
        });
        meshes.surface[1] = grid(start, end, 0.09f, [&](const float along, const float side) {
            const Vector3 p = beside(along, side);
            return water({p.x, p.z}, p.y);
        });
        meshes.brook = GetMeshBoundingBox(meshes.surface[1]);
        return meshes;
    }

    void unloadPondMeshes(const PondMeshes &meshes) {
        std::ranges::for_each(meshes.bed, UnloadMesh);
        std::ranges::for_each(meshes.surface, UnloadMesh);
    }
}
