#include "zioop/gui/world/island/rock_mesh.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float TURN = 2.0f * PI;

        struct Point {
            Vector3 position, normal;
            Vector2 under;
            float open;
        };

        struct RockGrid {
            int columns;
            int rows;
            std::vector<Point> points;

            [[nodiscard]] Point &at(const int i, const int j) {
                return points[static_cast<std::size_t>(std::clamp(j, 0, rows - 1)) * static_cast<std::size_t>(columns) + static_cast<std::size_t>((i + columns) % columns)];
            }
        };

        RockGrid carve(const HangingRock &rock, const std::function<float(float)> &outline, const std::function<float(float, float)> &top, const Vector3 brookLip) {
            const auto &[middle, depth, columns, rows, seed] = rock;
            const std::size_t width = static_cast<std::size_t>(columns);
            RockGrid grid{columns, rows, std::vector<Point>(width * static_cast<std::size_t>(rows))};
            const float size = std::min(depth / 9.0f, 1.0f);

            std::vector<int> all(width);
            std::ranges::iota(all, 0);
            std::for_each(std::execution::par, all.begin(), all.end(), [&](const int i) {
                const float angle = static_cast<float>(i) / static_cast<float>(columns) * TURN;
                const Vector2 way{std::cos(angle), std::sin(angle)};
                const float edge = outline(angle);
                const float lip = top(middle.x + way.x * (edge - 0.02f), middle.z + way.y * (edge - 0.02f));
                for (int j = 0; j < rows; ++j) {
                    Point &point = grid.points[static_cast<std::size_t>(j) * width + static_cast<std::size_t>(i)];
                    if (j < 2) {
                        const float r = edge - (j == 0 ? 0.35f : 0.06f);
                        const Vector2 at{middle.x + way.x * r, middle.z + way.y * r};
                        point = {{at.x, top(at.x, at.y) - (j == 0 ? 0.10f : 0.03f), at.y}, {}, {0.0f, 0.0f}, 1.0f};
                        continue;
                    }
                    const float t = static_cast<float>(j - 1) / static_cast<float>(rows - 2);
                    const float u = std::pow(t, 1.25f);
                    const float shape = std::pow(1.0f - std::pow(u, 1.35f), 0.74f);
                    const Vector3 flat{way.x * edge * shape, -u * depth, way.y * edge * shape};
                    const Vector3 p = Vector3Scale(flat, 1.0f / size);

                    const float started = smoothClamped(u * depth / size / 1.6f);
                    const float peak = std::pow(1.0f - std::abs(valueNoise({p.x * 0.17f + 3.0f, 0.5f, p.z * 0.17f + 3.0f}, seed)), 2.2f);
                    const float buttress = ridged({p.x * 0.42f, p.y * 0.10f, p.z * 0.42f}, 3, seed + 3);
                    const float ledge = ridged({p.x * 0.16f, p.y * 0.95f + 0.5f * valueNoise({p.x * 0.3f, p.y * 0.3f, p.z * 0.3f}, seed + 8), p.z * 0.16f}, 3, seed + 6);
                    const float crack = ridged({p.x * 1.35f, p.y * 0.95f, p.z * 1.35f}, 4, seed + 9);
                    const float lump = cloudy({p.x * 0.22f, p.y * 0.22f, p.z * 0.22f}, 2, seed + 13);

                    const float out = size * (started * (1.7f * lump + 1.9f * (buttress - 0.30f) - 0.9f * (ledge - 0.24f)) + (0.25f + 0.75f * started) * 0.62f * (crack - 0.26f))
                                      - 0.55f * size * smoothClamped(u * depth / size / 0.5f);
                    const float near = std::hypot(middle.x + way.x * edge - brookLip.x, middle.z + way.y * edge - brookLip.z);
                    const float push = Lerp(std::min(out, -0.35f), out, smoothClamped((near - 0.7f) / 1.8f));
                    const Vector3 away = Vector3Normalize({way.x, -0.15f - 1.6f * u * u, way.y});
                    const float keep = smoothClamped((1.0f - u) * 12.0f);
                    const float sink = u * (0.25f + 1.05f * peak) + 0.04f * started * (crack - 0.26f);
                    point.position = {
                        middle.x + flat.x + away.x * push * keep, lip - 0.07f - depth * sink + away.y * push * keep, middle.z + flat.z + away.z * push * keep
                    };
                    point.under = {lip - point.position.y, std::max(edge - std::hypot(point.position.x - middle.x, point.position.z - middle.z), 0.0f)};
                    point.open = Clamp((crack - 0.10f) * 3.2f, 0.0f, 1.0f) * Lerp(0.62f, 1.0f, Clamp(buttress * 2.6f, 0.0f, 1.0f));
                }
            });
            return grid;
        }

        void computeNormals(RockGrid &grid) {
            const int columns = grid.columns, rows = grid.rows;
            for (int j = 0; j < rows; ++j) {
                for (int i = 0; i < columns; ++i) {
                    const Vector3 across = Vector3Subtract(grid.at(i + 1, j).position, grid.at(i - 1, j).position);
                    const Vector3 down = Vector3Subtract(grid.at(i, j + 1).position, grid.at(i, j - 1).position);
                    grid.at(i, j).normal = Vector3Normalize(Vector3CrossProduct(across, down));
                }
            }
            for (int i = 0; i < columns; ++i) {
                grid.at(i, rows - 1).normal = {0.0f, -1.0f, 0.0f};
            }
        }

        Mesh buildSlice(RockGrid &grid, const int first, const int slice) {
            const int rows = grid.rows;
            const int wide = slice + 1;
            Mesh mesh{};
            mesh.vertexCount = wide * rows;
            mesh.triangleCount = slice * (rows - 1) * 2;
            const auto count = static_cast<unsigned>(mesh.vertexCount);
            mesh.vertices = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
            mesh.normals = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
            mesh.texcoords = static_cast<float *>(MemAlloc(count * 2 * sizeof(float)));
            mesh.colors = static_cast<unsigned char *>(MemAlloc(count * 4));
            mesh.indices = static_cast<unsigned short *>(MemAlloc(static_cast<unsigned>(mesh.triangleCount) * 3 * sizeof(unsigned short)));
            int t = 0;
            for (int j = 0; j < rows; ++j) {
                for (int i = 0; i < wide; ++i) {
                    const int v = j * wide + i;
                    const auto &[position, normal, under, open] = grid.at(first + i, j);
                    std::ranges::copy(std::array{position.x, position.y, position.z}, mesh.vertices + v * 3);
                    std::ranges::copy(std::array{normal.x, normal.y, normal.z}, mesh.normals + v * 3);
                    std::ranges::copy(std::array{under.x, under.y}, mesh.texcoords + v * 2);
                    std::ranges::fill_n(mesh.colors + v * 4, 4, static_cast<unsigned char>(open * 255.0f));
                    if (i < slice && j + 1 < rows) {
                        for (const int index: {v, v + 1, v + wide, v + 1, v + wide + 1, v + wide}) {
                            mesh.indices[t++] = static_cast<unsigned short>(index);
                        }
                    }
                }
            }
            UploadMesh(&mesh, false);
            return mesh;
        }
    }

    std::vector<Mesh> buildRockMeshes(
        const HangingRock &rock,
        const std::function<float(float)> &outline,
        const std::function<float(float, float)> &top,
        const Vector3 lip
    ) {
        RockGrid grid = carve(rock, outline, top, lip);
        computeNormals(grid);
        constexpr int slice = 128;
        std::vector<Mesh> meshes;
        for (int first = 0; first < rock.columns; first += slice) {
            meshes.push_back(buildSlice(grid, first, slice));
        }
        return meshes;
    }
}
