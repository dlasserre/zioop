#include "zioop/gui/island.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets.hpp"
#include "zioop/gui/terrain.hpp"
#include "zioop/gui/water_effects.hpp"

import std;

namespace gui {
    namespace {
        constexpr int ANGLES = 1440;
        constexpr float TURN = 2.0f * PI;
        constexpr float WIDTH = 0.44f; // Half of the brook.
        constexpr float SPEED = 0.95f, GRAVITY = 5.0f, FALLING = 2.7f; // Of the water, in cells and seconds.

        float smooth(const float t) {
            const float x = Clamp(t, 0.0f, 1.0f);
            return x * x * (3.0f - 2.0f * x);
        }

        // Smooth random value between -1 and 1.
        float noise(const Vector3 p, const unsigned seed) {
            const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
            const int x = static_cast<int>(fx), y = static_cast<int>(fy) * 7919, z = static_cast<int>(fz);
            const float tx = smooth(p.x - fx), ty = smooth(p.y - fy), tz = smooth(p.z - fz);
            const auto layer = [&](const int offset) {
                const int row = z + y + offset;
                return Lerp(Lerp(hash01(x, row, seed), hash01(x + 1, row, seed), tx),
                            Lerp(hash01(x, row + 1, seed), hash01(x + 1, row + 1, seed), tx), tz);
            };
            return Lerp(layer(0), layer(7919), ty) * 2.0f - 1.0f;
        }

        float cloudy(Vector3 p, const int octaves, const unsigned seed) {
            float sum = 0.0f, weight = 0.5f;
            for (int i = 0; i < octaves; ++i, weight *= 0.5f, p = Vector3Scale(p, 2.03f)) {
                sum += weight * noise(p, seed + static_cast<unsigned>(i));
            }
            return sum;
        }

        // Sharp crests, like split stone: 0 in the cracks, 1 on the edges.
        float split(Vector3 p, const int octaves, const unsigned seed) {
            float sum = 0.0f, weight = 0.55f;
            for (int i = 0; i < octaves; ++i, weight *= 0.45f, p = Vector3Scale(p, 2.17f)) {
                sum += weight * std::abs(noise(p, seed + static_cast<unsigned>(i)));
            }
            return sum;
        }
    }

    void Island::load() {
        const auto picture = [](const char *name) {
            Texture2D texture = LoadTexture(assetPath(name).c_str());
            if (texture.id == 0) {
                throw std::runtime_error(std::format("Unable to load {}", name));
            }
            GenTextureMipmaps(&texture);
            SetTextureFilter(texture, TEXTURE_FILTER_ANISOTROPIC_16X);
            SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
            return texture;
        };
        m_stone = picture("ile/Roche.jpg");
        m_relief = picture("ile/Roche_relief.jpg");

        const std::string fragment = "#version 330\n" + readText("shaders/pond_light.glsl") + readText("shaders/rock.fs");
        m_shader = LoadShaderFromMemory(readText("shaders/pond.vs").c_str(), fragment.c_str());
        if (GetShaderLocation(m_shader, "texture2") < 0) {
            throw std::runtime_error("Unable to load shader rock.fs");
        }
        m_shader.locs[SHADER_LOC_MAP_NORMAL] = GetShaderLocation(m_shader, "texture2");
        m_material = LoadMaterialDefault();
        m_material.shader = m_shader;
        SetMaterialTexture(&m_material, MATERIAL_MAP_DIFFUSE, m_stone);
        SetMaterialTexture(&m_material, MATERIAL_MAP_NORMAL, m_relief);
        m_waterShader = loadWaterShader("fall.fs");
        m_puff = loadPuff();
    }

    void Island::unload() {
        clear();
        if (m_shader.id != 0) {
            UnloadMaterial(m_material); // With its shader and its textures.
            m_shader = {};
            UnloadShader(m_waterShader);
            UnloadTexture(m_puff);
        }
    }

    void Island::clear() {
        for (const Mesh &rock: m_rocks) {
            UnloadMesh(rock);
        }
        m_rocks.clear();
        if (m_water.vertexCount > 0) {
            UnloadMesh(m_water);
            m_water = {};
        }
        m_stream.clear();
        m_islets.clear();
        m_reach.clear();
    }

    void Island::settle(const std::size_t width, const std::size_t height) {
        const Vector2 half{static_cast<float>(width) * 0.5f, static_cast<float>(height) * 0.5f};
        m_middle = {half.x - 0.5f, half.y - 0.5f};
        m_reach.resize(ANGLES);
        for (int i = 0; i < ANGLES; ++i) {
            const float angle = static_cast<float>(i) / ANGLES * TURN;
            const Vector2 way{std::cos(angle), std::sin(angle)};
            // Bays and headlands, then small notches.
            const float margin = std::min(11.5f, 9.6f + 2.6f * cloudy({way.x * 2.1f + 9.0f, 0.5f, way.y * 2.1f + 9.0f}, 2, 311)
                                 + 1.0f * cloudy({way.x * 9.0f + 40.0f, 0.5f, way.y * 9.0f + 40.0f}, 3, 331));
            float near = 0.0f, far = half.x + half.y + 20.0f;
            for (int step = 0; step < 24; ++step) {
                const float middle = (near + far) * 0.5f;
                const float outside = std::hypot(std::max(std::abs(way.x) * middle - half.x, 0.0f), std::max(std::abs(way.y) * middle - half.y, 0.0f));
                (outside < margin ? near : far) = middle;
            }
            m_reach[static_cast<std::size_t>(i)] = near;
        }

        const Vector2 side{half.x + 9.5f, half.y + 9.5f};
        m_islets = {
            {{m_middle.x - side.x * 1.42f, 1.8f, m_middle.y - side.y * 0.62f}, 2.5f, 1u},
            {{m_middle.x - side.x * 0.62f, -1.2f, m_middle.y - side.y * 1.52f}, 2.0f, 2u},
            {{m_middle.x + side.x * 0.55f, 2.6f, m_middle.y - side.y * 1.60f}, 2.9f, 3u},
            {{m_middle.x + side.x * 1.55f, -0.6f, m_middle.y - side.y * 0.45f}, 2.2f, 4u},
            {{m_middle.x - side.x * 1.55f, -2.2f, m_middle.y + side.y * 0.70f}, 1.9f, 5u},
            {{m_middle.x - side.x * 0.40f, 1.2f, m_middle.y + side.y * 1.62f}, 2.4f, 6u},
            {{m_middle.x + side.x * 1.35f, -3.0f, m_middle.y + side.y * 0.95f}, 1.5f, 7u},
            {{m_middle.x - side.x * 2.05f, 4.2f, m_middle.y - side.y * 1.35f}, 3.2f, 8u}
        };
    }

    float Island::reach(const float angle) const {
        const float place = angle / TURN * ANGLES + ANGLES;
        const int first = static_cast<int>(place);
        return Lerp(m_reach[static_cast<std::size_t>(first % ANGLES)], m_reach[static_cast<std::size_t>((first + 1) % ANGLES)],
                    place - static_cast<float>(first));
    }

    float Island::inside(const float x, const float z) const {
        const float dx = x - m_middle.x, dz = z - m_middle.y;
        return reach(std::atan2(dz, dx)) - std::hypot(dx, dz);
    }

    Vector2 Island::hold(const float x, const float z) const {
        const float distance = std::hypot(x - m_middle.x, z - m_middle.y);
        const float over = -inside(x, z);
        return over <= 0.0f ? Vector2{x, z} : Vector2Lerp({x, z}, m_middle, over / distance);
    }

    void Island::pour(const Vector2 from, const float level) {
        const std::array<Vector2, 7> path{{{0.3f, -1.0f}, {0.0f, 0.0f}, {-0.8f, 2.2f}, {-0.2f, 4.4f}, {-1.9f, 6.6f}, {-2.9f, 9.4f}, {-4.9f, 14.0f}}};
        constexpr int bends = static_cast<int>(path.size()) - 3, steps = 60;
        m_out = {0.0f, 1.0f};
        m_banks = {from, from};
        float length = 0.0f;
        for (int i = 0; i < 4000; ++i) {
            const int bend = i / steps;
            const float t = static_cast<float>(i % steps) / steps;
            Vector2 p;
            if (bend < bends) {
                const Vector2 *point = path.data() + bend;
                p = Vector2Add(from, GetSplinePointCatmullRom(point[0], point[1], point[2], point[3], t));
            } else { // The edge is still far: straight on.
                p = {m_stream.back().x + m_out.x * 0.05f, m_stream.back().z + m_out.y * 0.05f};
            }
            if (inside(p.x, p.y) < 0.02f && m_stream.size() > 1) {
                return;
            }
            if (!m_stream.empty()) {
                length += std::hypot(p.x - m_stream.back().x, p.y - m_stream.back().z);
            }
            m_stream.push_back({p.x, level - 0.035f * std::max(length - 1.0f, 0.0f), p.y});
            m_banks = {Vector2Min(m_banks.min, p), Vector2Max(m_banks.max, p)};
            if (bend < bends && m_stream.size() > 6) {
                const Vector3 before = m_stream[m_stream.size() - 6];
                m_out = Vector2Normalize({p.x - before.x, p.y - before.z});
            }
        }
    }

    Island::Near Island::streamAt(const float x, const float z) const {
        Near near{1000.0f, 0.0f, 0.0f};
        constexpr float margin = 3.0f;
        if (x < m_banks.min.x - margin || x > m_banks.max.x + margin || z < m_banks.min.y - margin || z > m_banks.max.y + margin) {
            return near; // Far from the water.
        }
        float along = 0.0f;
        for (std::size_t i = 0; i < m_stream.size(); i += 2) {
            const float distance = std::hypot(x - m_stream[i].x, z - m_stream[i].z);
            if (i > 0) {
                along += std::hypot(m_stream[i].x - m_stream[i - 2].x, m_stream[i].z - m_stream[i - 2].z);
            }
            if (distance < near.distance) {
                near = {distance, m_stream[i].y, along};
            }
        }
        return near;
    }

    float Island::shape(const float x, const float z, const float natural) const {
        const auto [distance, level, along] = streamAt(x, z);
        const float wide = distance + 0.22f * noise({x * 1.9f, 0.5f, z * 1.9f}, 351);
        if (wide > 2.6f) {
            return natural;
        }
        const float bed = level - 0.26f + 0.40f * smooth((wide - 0.20f) / 0.45f);
        const float dug = Lerp(bed, natural, smooth((wide - 0.45f) / 2.0f));
        return Lerp(std::min(natural, dug), dug, smooth((along - 0.8f) / 1.0f));
    }

    // The current of the brook, just over its water, then three sheets that fall in the void. See fall.fs for the coordinates.
    void Island::buildWater() {
        constexpr int across = 9, drops = 90, sheets = 3;
        const int brook = static_cast<int>(m_stream.size());
        const int rows = brook + sheets * drops;
        m_water.vertexCount = rows * across;
        m_water.triangleCount = (brook - 1 + sheets * (drops - 1)) * (across - 1) * 2;
        const auto count = static_cast<unsigned>(m_water.vertexCount);
        m_water.vertices = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
        m_water.normals = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
        m_water.texcoords = static_cast<float *>(MemAlloc(count * 2 * sizeof(float)));
        m_water.colors = static_cast<unsigned char *>(MemAlloc(count * 4));
        m_water.indices = static_cast<unsigned short *>(MemAlloc(static_cast<unsigned>(m_water.triangleCount) * 3 * sizeof(unsigned short)));

        int row = 0, t = 0;
        const auto add = [&](const Vector3 middle, const Vector2 way, const float half, const Vector3 normal, const float sheet, const float seconds,
                             const float broken, const float alpha, const bool joined) {
            for (int i = 0; i < across; ++i) {
                const int v = row * across + i;
                const float side = static_cast<float>(i) / static_cast<float>(across - 1);
                const float off = (side * 2.0f - 1.0f) * half;
                std::ranges::copy(std::array{middle.x - way.y * off, middle.y, middle.z + way.x * off}, m_water.vertices + v * 3);
                std::ranges::copy(std::array{normal.x, normal.y, normal.z}, m_water.normals + v * 3);
                std::ranges::copy(std::array{sheet + 0.002f + side * 0.996f, 1.0f - seconds}, m_water.texcoords + v * 2);
                const auto byte = [](const float value) { return static_cast<unsigned char>(Clamp(value, 0.0f, 1.0f) * 255.0f); };
                std::ranges::copy(std::array<unsigned char, 4>{byte(broken), 0, 0, byte(alpha)}, m_water.colors + v * 4);
                if (joined && i + 1 < across) {
                    for (const int index: {v - across, v - across + 1, v, v - across + 1, v + 1, v}) {
                        m_water.indices[t++] = static_cast<unsigned short>(index);
                    }
                }
            }
            ++row;
        };

        float walked = 0.0f;
        for (int i = 0; i < brook; ++i) {
            const Vector3 here = m_stream[static_cast<std::size_t>(i)];
            const Vector3 last = m_stream[static_cast<std::size_t>(std::max(i - 1, 0))], next = m_stream[static_cast<std::size_t>(std::min(i + 1, brook - 1))];
            walked += std::hypot(here.x - last.x, here.z - last.z);
            const float riffle = smooth((noise({walked * 0.9f, 0.5f, 3.0f}, 361) - 0.15f) / 0.5f);
            add({here.x, here.y + 0.015f, here.z}, Vector2Normalize({next.x - last.x, next.z - last.z}), WIDTH, {0.0f, 1.0f, 0.0f}, -1.0f, walked / SPEED,
                Lerp(0.10f + 0.30f * riffle, 0.60f, smooth(1.0f - static_cast<float>(brook - i) / 14.0f)), smooth((walked - 0.5f) / 1.5f), i > 0);
        }
        const Vector3 lip = m_stream.back();
        for (int sheet = 0; sheet < sheets; ++sheet) {
            const float speed = SPEED * std::array{1.0f, 1.28f, 0.78f}[static_cast<std::size_t>(sheet)];
            const float shift = std::array{0.0f, 0.10f, -0.12f}[static_cast<std::size_t>(sheet)];
            for (int i = 0; i < drops; ++i) {
                const float seconds = FALLING * static_cast<float>(i) / static_cast<float>(drops - 1);
                const float out = speed * seconds - 0.02f;
                const Vector3 middle{lip.x + m_out.x * out - m_out.y * shift, lip.y + 0.01f - GRAVITY * 0.5f * seconds * seconds, lip.z + m_out.y * out + m_out.x * shift};
                const Vector3 normal = Vector3Normalize({m_out.x * GRAVITY * seconds, speed, m_out.y * GRAVITY * seconds});
                add(middle, m_out, WIDTH * (0.86f + 0.42f * seconds * seconds * 0.5f), normal, static_cast<float>(sheet), walked / SPEED + seconds,
                    0.35f + 1.3f * seconds, 1.0f - smooth((seconds - 1.2f) / (FALLING - 1.25f)), i > 0);
            }
        }
        UploadMesh(&m_water, false);
    }

    float Island::edgeOf(const Islet &islet, const float angle) {
        return islet.radius * (1.0f + 0.35f * cloudy({std::cos(angle) * 1.6f + 5.0f, 0.5f, std::sin(angle) * 1.6f + 5.0f}, 3, 400 + islet.seed * 10));
    }

    float Island::topOf(const Islet &islet, const float x, const float z) {
        const float far = std::hypot(x, z) / edgeOf(islet, std::atan2(z, x));
        return islet.position.y + 0.16f * islet.radius * (1.0f - far * far)
               + 0.20f * cloudy({x * 0.7f, 0.5f, z * 0.7f}, 2, 500 + islet.seed) - 0.18f * smooth((far - 0.82f) / 0.18f);
    }

    void Island::build(const Heights &ground) {
        hang({m_middle.x, 0.0f, m_middle.y}, std::min(m_reach.front() * 0.62f, 12.0f), 1408, 260, 700, [this](const float angle) { return reach(angle); }, ground);
        buildWater();
        for (const Islet &islet: m_islets) {
            hang(islet.position, islet.radius * 1.45f, 256, 120, 800 + islet.seed * 20,
                 [&](const float angle) { return edgeOf(islet, angle); },
                 [&](const float x, const float z) { return topOf(islet, x - islet.position.x, z - islet.position.z); });
        }
    }

    void Island::hang(const Vector3 middle, const float depth, const int columns, const int rows, const unsigned seed,
                      const std::function<float(float)> &outline, const Heights &top) {
        struct Point {
            Vector3 position, normal;
            Vector2 under; // Depth under the edge, and distance back from it.
            float open;    // 0 at the bottom of a crack.
        };
        const std::size_t width = static_cast<std::size_t>(columns);
        std::vector<Point> points(width * static_cast<std::size_t>(rows));
        const float size = std::min(depth / 9.0f, 1.0f); // The small rocks have small details.

        std::vector<int> all(width);
        std::ranges::iota(all, 0);
        std::for_each(std::execution::par, all.begin(), all.end(), [&](const int i) { // Each column on its own.
            const float angle = static_cast<float>(i) / static_cast<float>(columns) * TURN;
            const Vector2 way{std::cos(angle), std::sin(angle)};
            const float edge = outline(angle);
            const float lip = top(middle.x + way.x * (edge - 0.02f), middle.z + way.y * (edge - 0.02f));
            for (int j = 0; j < rows; ++j) {
                Point &point = points[static_cast<std::size_t>(j) * width + static_cast<std::size_t>(i)];
                if (j < 2) {
                    // Hidden under the grass: closes the gap.
                    const float r = edge - (j == 0 ? 0.35f : 0.06f);
                    const Vector2 at{middle.x + way.x * r, middle.z + way.y * r};
                    point = {{at.x, top(at.x, at.y) - (j == 0 ? 0.10f : 0.03f), at.y}, {}, {0.0f, 0.0f}, 1.0f};
                    continue;
                }
                const float t = static_cast<float>(j - 1) / static_cast<float>(rows - 2);
                const float u = std::pow(t, 1.25f); // More points near the edge.
                const float shape = std::pow(1.0f - std::pow(u, 1.35f), 0.74f);
                const Vector3 flat{way.x * edge * shape, -u * depth, way.y * edge * shape};
                const Vector3 p = Vector3Scale(flat, 1.0f / size);

                // Hanging peaks, tall buttresses, ledges, then cracks.
                const float started = smooth(u * depth / size / 1.6f);
                const float peak = std::pow(1.0f - std::abs(noise({p.x * 0.17f + 3.0f, 0.5f, p.z * 0.17f + 3.0f}, seed)), 2.2f);
                const float buttress = split({p.x * 0.42f, p.y * 0.10f, p.z * 0.42f}, 3, seed + 3);
                const float ledge = split({p.x * 0.16f, p.y * 0.95f + 0.5f * noise({p.x * 0.3f, p.y * 0.3f, p.z * 0.3f}, seed + 8), p.z * 0.16f}, 3, seed + 6);
                const float crack = split({p.x * 1.35f, p.y * 0.95f, p.z * 1.35f}, 4, seed + 9);
                const float lump = cloudy({p.x * 0.22f, p.y * 0.22f, p.z * 0.22f}, 2, seed + 13);

                const float out = size * (started * (1.7f * lump + 1.9f * (buttress - 0.30f) - 0.9f * (ledge - 0.24f)) + (0.25f + 0.75f * started) * 0.62f * (crack - 0.26f))
                                  - 0.55f * size * smooth(u * depth / size / 0.5f); // Undercut: the grass leans over the void.
                // Behind the falling water, the cliff stays back.
                const float near = std::hypot(middle.x + way.x * edge - m_stream.back().x, middle.z + way.y * edge - m_stream.back().z);
                const float push = Lerp(std::min(out, -0.35f), out, smooth((near - 0.7f) / 1.8f));
                const Vector3 away = Vector3Normalize({way.x, -0.15f - 1.6f * u * u, way.y});
                const float keep = smooth((1.0f - u) * 12.0f); // All the columns meet at the tip.
                const float sink = u * (0.25f + 1.05f * peak) + 0.04f * started * (crack - 0.26f);
                point.position = {
                    middle.x + flat.x + away.x * push * keep, lip - 0.07f - depth * sink + away.y * push * keep, middle.z + flat.z + away.z * push * keep
                };
                point.under = {lip - point.position.y, std::max(edge - std::hypot(point.position.x - middle.x, point.position.z - middle.z), 0.0f)};
                point.open = Clamp((crack - 0.10f) * 3.2f, 0.0f, 1.0f) * Lerp(0.62f, 1.0f, Clamp(buttress * 2.6f, 0.0f, 1.0f));
            }
        });
        const auto at = [&](const int i, const int j) -> Point & {
            return points[static_cast<std::size_t>(std::clamp(j, 0, rows - 1)) * width + static_cast<std::size_t>((i + columns) % columns)];
        };
        for (int j = 0; j < rows; ++j) {
            for (int i = 0; i < columns; ++i) {
                const Vector3 across = Vector3Subtract(at(i + 1, j).position, at(i - 1, j).position);
                const Vector3 down = Vector3Subtract(at(i, j + 1).position, at(i, j - 1).position);
                at(i, j).normal = Vector3Normalize(Vector3CrossProduct(across, down));
            }
        }
        for (int i = 0; i < columns; ++i) {
            at(i, rows - 1).normal = {0.0f, -1.0f, 0.0f};
        }

        // Cut in slices: the indices of a mesh only have 16 bits.
        constexpr int slice = 128;
        for (int first = 0; first < columns; first += slice) {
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
                    const auto &[position, normal, under, open] = at(first + i, j);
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
            m_rocks.push_back(mesh);
        }
    }

    void Island::draw(const Lighting &lighting) const {
        lighting.shareWith(m_shader);
        for (const Mesh &rock: m_rocks) {
            DrawMesh(rock, m_material, MatrixIdentity());
        }
    }

    void Island::drawWater(const Lighting &lighting, const float time) const {
        lighting.shareWith(m_waterShader);
        SetShaderValue(m_waterShader, GetShaderLocation(m_waterShader, "time"), &time, SHADER_UNIFORM_FLOAT);
        Material material = m_material;
        material.shader = m_waterShader;
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        DrawMesh(m_water, material, MatrixIdentity());
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
    }

    // The fall turns to mist before it reaches the clouds.
    void Island::drawMist(const Camera3D &camera, const float time, const float night) const {
        const Vector3 lip = m_stream.back();
        BeginBlendMode(BLEND_ALPHA);
        for (int i = 0; i < 90; ++i) {
            const float life = std::fmod(time * (0.16f + 0.06f * hash01(i, 1, 371)) + hash01(i, 2, 371), 1.0f);
            const float seconds = 0.7f + (FALLING - 0.5f) * life;
            const float out = SPEED * seconds + (hash01(i, 3, 371) - 0.5f) * (0.5f + 1.6f * life);
            const float side = (hash01(i, 4, 371) - 0.5f) * (0.7f + 2.0f * life);
            const Vector3 at{lip.x + m_out.x * out - m_out.y * side, lip.y - GRAVITY * 0.42f * seconds * seconds, lip.z + m_out.y * out + m_out.x * side};
            DrawBillboard(camera, m_puff, at, 0.4f + 1.9f * life, mistColor(night, 0.09f * std::sin(PI * life)));
        }
        EndBlendMode();
    }
}
