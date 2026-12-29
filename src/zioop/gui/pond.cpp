#include "zioop/gui/pond.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/terrain.hpp"
#include "zioop/gui/water_effects.hpp"

import std;


namespace gui {
    namespace {
        // Local frame: the foot of the cliff is at the origin, the pond is in front of it, toward +z.
        constexpr float ANGLE = 80.0f * DEG2RAD;
        constexpr float MODEL_SCALE = 0.1f;
        constexpr float WATERLINE = 0.3f; // Of the cliff model, in cells: the waterfall was computed for this level.
        constexpr Vector2 CENTER{0.1f, 1.80f};
        constexpr Vector2 HALF{2.75f, 2.05f};
        constexpr float BANK = 1.6f;
        constexpr float HILL = 2.72f;
        constexpr float STREAM_STEP = 22.0f; // Points of the brook in a cell, about.
        constexpr float REACH = 11.0f; // Beyond this distance, the ground is left alone.

        // Where the carps swim, in the local frame: far enough from the wreck, its masts, the chest and the shore.
        struct Loop {
            Vector2 center, half, uneven;
            float depth, speed;
        };
        constexpr std::array<Loop, 3> LOOPS{{
            {{-0.16f, 2.10f}, {2.03f, 0.97f}, {-0.16f, 0.11f}, 0.12f, 0.15f},
            {{-0.95f, 2.55f}, {0.69f, 0.51f}, {-0.01f, 0.01f}, 0.23f, -0.36f},
            {{1.24f, 2.10f}, {0.72f, 0.84f}, {-0.11f, 0.03f}, 0.23f, -0.31f}
        }};

        // Where the water falls in the pond, and how strongly.
        constexpr std::array<Vector3, 2> IMPACTS{{{-0.10f, 0.49f, 1.0f}, {0.51f, 0.68f, 0.35f}}};

        float smooth(const float t) {
            const float x = Clamp(t, 0.0f, 1.0f);
            return x * x * (3.0f - 2.0f * x);
        }

        float noise(const float x, const float z, const unsigned seed) {
            const int x0 = static_cast<int>(std::floor(x)), z0 = static_cast<int>(std::floor(z));
            const float tx = smooth(x - static_cast<float>(x0)), tz = smooth(z - static_cast<float>(z0));
            return Lerp(Lerp(hash01(x0, z0, seed), hash01(x0 + 1, z0, seed), tx),
                        Lerp(hash01(x0, z0 + 1, seed), hash01(x0 + 1, z0 + 1, seed), tx), tz);
        }

        // A grid over the pond, in world space. "point" fills the position, the normal and the two texture coordinates.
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

        struct Vertex {
            Vector3 position, normal;
            Vector2 coords;
        };
    }

    void Pond::load(const std::function<void()> &loaded) {
        constexpr std::array<std::string_view, static_cast<std::size_t>(Item::Count)> names{
            "Falaise", "Epave", "Coffre", "Nenuphar_1", "Nenuphar_2", "Nenuphar_3", "Lotus_1", "Lotus_2", "Lotus_3",
            "Roseau_1", "Roseau_2", "Roseau_3", "Koi_1", "Koi_2", "Koi_3", "Koi_4"
        };
        for (std::size_t i = 0; i < names.size(); ++i) {
            m_models[i] = loadModel(std::format("etang/{}.glb", names[i]));
            loaded();
        }

        const auto path = assetPath("etang/Cascade.glb");
        m_fall = LoadModel(path.c_str());
        loaded();
        m_pebbles = LoadTexture(assetPath("etang/Galets.jpg").c_str());
        if (m_fall.meshCount == 0 || m_pebbles.id == 0) {
            throw std::runtime_error("Unable to load the waterfall");
        }
        GenTextureMipmaps(&m_pebbles);
        SetTextureFilter(m_pebbles, TEXTURE_FILTER_ANISOTROPIC_16X);
        SetTextureWrap(m_pebbles, TEXTURE_WRAP_REPEAT);
        loaded();

        m_puff = loadPuff();
        m_waterShader = loadWaterShader("pond.fs");
        m_waterTimeLoc = GetShaderLocation(m_waterShader, "time");
        m_waterFrameLoc = GetShaderLocation(m_waterShader, "frame");
        m_waterImpactsLoc = GetShaderLocation(m_waterShader, "impacts");
        m_fallShader = loadWaterShader("fall.fs");
        m_fallTimeLoc = GetShaderLocation(m_fallShader, "time");
        m_material = LoadMaterialDefault();
    }

    void Pond::unload() {
        clear();
        for (auto &model: m_models) {
            unloadModel(model);
        }
        UnloadModel(m_fall);
        UnloadTexture(m_pebbles);
        UnloadTexture(m_puff);
        UnloadShader(m_waterShader);
        UnloadShader(m_fallShader);
        if (m_scene.id != 0) {
            UnloadRenderTexture(m_scene);
            m_scene = {};
        }
        m_material.maps[MATERIAL_MAP_DIFFUSE].texture = {};
        UnloadMaterial(m_material);
    }

    void Pond::clear() {
        if (m_ready) {
            std::ranges::for_each(m_bed, UnloadMesh);
            std::ranges::for_each(m_surface, UnloadMesh);
        }
        m_ready = false;
        m_still.clear();
        m_floating.clear();
        m_surroundings.clear();
    }

    Vector2 Pond::toLocal(const float x, const float z) const {
        const float dx = x - m_origin.x, dz = z - m_origin.y;
        return {dx * std::cos(ANGLE) - dz * std::sin(ANGLE), dx * std::sin(ANGLE) + dz * std::cos(ANGLE)};
    }

    Vector2 Pond::toWorld(const float x, const float z) const {
        return {m_origin.x + x * std::cos(ANGLE) + z * std::sin(ANGLE), m_origin.y - x * std::sin(ANGLE) + z * std::cos(ANGLE)};
    }

    float Pond::shoreAt(const Vector2 local) const {
        const Vector2 p = Vector2Subtract(local, CENTER);
        const float ellipse = std::max(std::hypot(p.x / HALF.x, p.y / HALF.y), 0.001f);
        const float wobble = 0.55f * (noise(local.x * 0.9f + 20.0f, local.y * 0.9f + 20.0f, 41) - 0.5f)
                             + 0.16f * (noise(local.x * 2.7f + 20.0f, local.y * 2.7f + 20.0f, 43) - 0.5f);
        return std::hypot(p.x, p.y) * (1.0f - 1.0f / ellipse) + wobble;
    }

    float Pond::hillAt(const Vector2 local) const {
        // Wide on the sides, steep in front, where the cliff hides it.
        const float flank = smooth((std::abs(local.x) - 1.6f) / 1.7f);
        const float side = std::max(std::abs(local.x) - 1.7f, 0.0f) * 0.40f;
        const float front = std::max(local.y + 1.2f + 1.0f * flank, 0.0f) * Lerp(1.0f, 0.48f, flank);
        const float back = std::max(-7.2f - local.y, 0.0f);
        return smooth(1.0f - std::hypot(side, front + back) / 1.15f);
    }

    // 1 in the bed of the brook that feeds the waterfall.
    float Pond::brookAt(const Vector2 local) const {
        if (local.y > -0.9f || local.y < -2.75f) {
            return 0.0f;
        }
        constexpr std::array<Vector2, 4> path{{{0.11f, -1.3f}, {0.16f, -1.6f}, {0.06f, -2.0f}, {0.26f, -2.6f}}};
        float x = path.front().x;
        for (std::size_t i = 1; i < path.size(); ++i) {
            x = Lerp(x, path[i].x, Clamp((path[i - 1].y - local.y) / (path[i - 1].y - path[i].y), 0.0f, 1.0f));
        }
        return smooth((0.31f - std::abs(local.x - x)) / 0.12f) * smooth((local.y + 2.75f) / 0.15f);
    }

    void Pond::settle(const std::size_t, const std::size_t height, const Heights &natural) {
        m_origin = {-6.0f, static_cast<float>(height - 1) * 0.5f + 0.6f};
        // The surface is level with the lowest point of the bank.
        m_level = std::numeric_limits<float>::max();
        for (int i = 0; i <= 24; ++i) {
            const float angle = PI * static_cast<float>(i) / 24.0f;
            const Vector2 p = toWorld(CENTER.x + std::cos(angle) * (HALF.x + 0.9f), CENTER.y + std::sin(angle) * (HALF.y + 0.9f));
            m_level = std::min(m_level, natural(p.x, p.y) - 0.04f);
        }
    }

    float Pond::shape(const float x, const float z, const float natural) const {
        if (std::hypot(x - m_origin.x, z - m_origin.y) > REACH) {
            return natural;
        }
        const Vector2 local = toLocal(x, z);
        const float shore = shoreAt(local);
        float height = natural;
        if (shore <= 0.0f) {
            // A shallow shelf, then the deep part.
            height = m_level - 0.12f * smooth(-shore / 0.3f) - 0.68f * smooth((-shore - 0.2f) / 1.0f)
                     + 0.05f * (noise(x * 2.1f, z * 2.1f, 47) - 0.5f);
        } else if (shore < BANK) {
            height = Lerp(m_level + 0.09f * smooth(shore / 0.35f), natural, smooth(shore / BANK));
        }
        const float hill = hillAt(local);
        if (hill > 0.0f) {
            const float brook = brookAt(local);
            const float uneven = 0.30f * (noise(x * 0.8f, z * 0.8f, 53) - 0.35f) * smooth((std::hypot(local.x, local.y + 1.8f) - 1.0f) / 1.5f);
            height = Lerp(height, m_level - WATERLINE + HILL + uneven * (1.0f - brook), hill) - 0.13f * brook * hill;
        }
        return height;
    }

    float Pond::meadow(const float x, const float z) const {
        if (std::hypot(x - m_origin.x, z - m_origin.y) > REACH) {
            return 1.0f;
        }
        const Vector2 local = toLocal(x, z);
        const float width = 2.9f - 0.95f * smooth((-0.1f - local.y) / 0.8f);
        const float cliff = std::max({std::abs(local.x) - width, -0.95f - local.y, local.y - 0.6f});
        return smooth((shoreAt(local) - 0.10f) / 0.35f) * smooth(cliff / 0.2f) * (1.0f - brookAt(local));
    }

    float Pond::moss(const float x, const float z) const {
        if (std::hypot(x - m_origin.x, z - m_origin.y) > REACH) {
            return 0.0f;
        }
        const Vector2 local = toLocal(x, z);
        const float cliff = std::max({std::abs(local.x) - 3.0f, -1.2f - local.y, local.y - 0.7f});
        const float hill = hillAt(local);
        return std::max({smooth(-cliff / 0.2f + 1.0f), brookAt(local), smooth(hill * 8.0f) * smooth((1.0f - hill) * 12.0f + 0.3f)});
    }

    bool Pond::hides(const Vector2 position) const {
        const Vector2 local = toLocal(position.x, position.y);
        return local.y > 0.6f && local.y < 5.6f && std::abs(local.x) < 3.9f;
    }

    std::vector<Pond::Area> Pond::areas() const {
        return {
            {toWorld(-0.8f, 1.8f), toWorld(1.0f, 1.8f), 1.95f},
            {toWorld(-2.3f, -0.35f), toWorld(2.2f, -0.35f), 0.95f},
            {toWorld(0.1f, -1.0f), toWorld(0.26f, -2.6f), 0.32f}
        };
    }

    void Pond::build(const Heights &ground, const std::vector<Vector3> &stream, const Heights &brook) {
        const auto on = [&](const float x, const float z) {
            const Vector2 p = toWorld(x, z);
            return Vector3{p.x, ground(p.x, p.y), p.y};
        };
        const auto afloat = [&](const float x, const float z, const float above) {
            const Vector2 p = toWorld(x, z);
            return Vector3{p.x, m_level + above, p.y};
        };
        const Vector2 low{CENTER.x - HALF.x - 0.75f, CENTER.y - HALF.y - 0.4f};
        const Vector2 high{CENTER.x + HALF.x + 0.75f, CENTER.y + HALF.y + 0.75f};

        // The bed goes a little up the bank, where it slips under the grass with an uneven edge.
        const auto shoreOf = [&](const Vector2 p, const float half) { return std::min(shoreAt(toLocal(p.x, p.y)), brook(p.x, p.y) - half); };
        const auto pebbles = [&](const Vector2 at) {
            constexpr float e = 0.05f;
            const auto [x, z] = toLocal(at.x, at.y);
            const Vector3 p{at.x, ground(at.x, at.y), at.y};
            const float shore = shoreOf(at, 0.62f);
            const float edge = 0.16f + 0.22f * noise(x * 3.1f + 9.0f, z * 3.1f + 9.0f, 59);
            const float rise = 0.016f - 0.09f * smooth((shore - edge) / 0.25f) - 0.25f * smooth(hillAt({x, z}) * 25.0f);
            const Vector3 normal = Vector3Normalize({ground(p.x - e, p.z) - ground(p.x + e, p.z), 2.0f * e, ground(p.x, p.z - e) - ground(p.x, p.z + e)});
            return Vertex{{p.x, p.y + rise, p.z}, normal, {x * 0.62f, z * 0.62f}};
        };
        const auto water = [&](const Vector2 at, const float level) {
            const float inside = -shoreOf(at, 0.50f);
            return Vertex{{at.x, level, at.y}, {0.0f, 1.0f, 0.0f}, {std::min(level - ground(at.x, at.y), inside), inside}};
        };
        m_bed[0] = grid(low, high, 0.05f, [&](const float x, const float z) { return pebbles(toWorld(x, z)); });
        m_surface[0] = grid(low, high, 0.09f, [&](const float x, const float z) { return water(toWorld(x, z), m_level); });

        // A ribbon along the brook, a little wider than its water. "along" counts the points of the stream.
        const auto beside = [&](const float along, const float side) {
            const float last = static_cast<float>(stream.size() - 1), place = std::min(along * STREAM_STEP, last);
            const auto point = [&](const float i) { return stream[static_cast<std::size_t>(Clamp(i, 0.0f, last))]; };
            const Vector3 here = Vector3Lerp(point(place), point(place + 1.0f), place - std::floor(place));
            const Vector3 way = Vector3Normalize(Vector3Subtract(point(place + 4.0f), point(place - 4.0f)));
            return Vector3{here.x - way.z * side, here.y, here.z + way.x * side};
        };
        const Vector2 start{0.0f, -0.95f}, end{static_cast<float>(stream.size() - 1) / STREAM_STEP, 0.95f};
        m_bed[1] = grid(start, end, 0.06f, [&](const float along, const float side) {
            const Vector3 p = beside(along, side);
            return pebbles({p.x, p.z});
        });
        m_surface[1] = grid(start, end, 0.09f, [&](const float along, const float side) {
            const Vector3 p = beside(along, side);
            return water({p.x, p.z}, p.y);
        });
        m_brook = GetMeshBoundingBox(m_surface[1]);

        const Vector2 cliff = toWorld(0.0f, 0.0f);
        m_still.push_back({Item::Cliff, {cliff.x, m_level - WATERLINE, cliff.y}, MODEL_SCALE, ANGLE, 0.0f});

        Vector3 spot = on(-0.40f, 2.20f);
        spot.y -= 0.02f;
        m_still.push_back({Item::Wreck, spot, 0.118f, ANGLE + 62.0f * DEG2RAD, 0.0f});
        spot = on(1.40f, 2.55f);
        spot.y -= 0.03f;
        m_still.push_back({Item::Chest, spot, 0.078f, ANGLE + 0.35f, 0.0f});

        int seed = 0;
        const auto random = [&seed] { return hash01(seed++, 11, 977); };

        // Water lilies, in rafts along the shore, away from the falling water.
        std::vector<Vector3> taken; // Local position and radius.
        for (int i = 0; i < 1400 && taken.size() < 62; ++i) {
            const float x = Lerp(low.x, high.x, random()), z = Lerp(low.y, high.y, random());
            const int kind = static_cast<int>(random() * 3.0f);
            const float scale = 0.075f + 0.045f * random();
            const float radius = scale * std::array{1.55f, 1.25f, 0.95f}[kind];
            const float shore = shoreAt({x, z}), turn = random() * 2.0f * PI, phase = random() * 2.0f * PI;
            const bool splashed = std::ranges::any_of(IMPACTS, [&](const Vector3 &impact) {
                return std::hypot(x - impact.x, z - impact.y) < 0.75f + 0.65f * impact.z;
            });
            const float raft = noise(x * 1.15f + 70.0f, z * 1.15f + 70.0f, 61);
            const bool overlaps = std::ranges::any_of(taken, [&](const Vector3 &other) {
                return std::hypot(x - other.x, z - other.y) < (radius + other.z) * 0.93f;
            });
            if (shore > -radius - 0.03f || shore < -1.25f || raft < 0.50f + 0.13f * smooth((-shore - 0.4f) / 0.8f) || splashed || overlaps) {
                continue;
            }
            taken.push_back({x, z, radius});
            m_floating.push_back({static_cast<Item>(static_cast<int>(Item::PadLarge) + kind), afloat(x, z, 0.008f), scale, turn, phase});
            if (taken.size() % 5 == 2) {
                // The flower stands in the notch of a leaf.
                const auto flower = static_cast<Item>(static_cast<int>(Item::LotusPink) + static_cast<int>(taken.size() / 5) % 3);
                const Vector2 p = {m_floating.back().position.x + std::cos(turn) * radius * 0.8f, m_floating.back().position.z - std::sin(turn) * radius * 0.8f};
                m_floating.push_back({flower, {p.x, m_level + 0.004f, p.y}, 0.115f, turn, phase});
            }
        }

        // Reeds on both sides, never in front of the wreck.
        for (const float degrees: {-14.0f, -3.0f, 9.0f, 21.0f, 36.0f, 128.0f, 143.0f, 155.0f, 168.0f, 181.0f, 193.0f}) {
            const float angle = (degrees + 5.0f * (random() - 0.5f)) * DEG2RAD;
            float reach = 0.4f;
            while (reach < 1.4f && shoreAt({CENTER.x + std::cos(angle) * HALF.x * reach, CENTER.y + std::sin(angle) * HALF.y * reach}) < -0.10f) {
                reach += 0.01f;
            }
            const float x = CENTER.x + std::cos(angle) * HALF.x * reach, z = CENTER.y + std::sin(angle) * HALF.y * reach;
            const bool front = degrees > 30.0f && degrees < 150.0f;
            m_still.push_back({static_cast<Item>(static_cast<int>(Item::ReedA) + static_cast<int>(random() * 3.0f)),
                               afloat(x, z, -0.02f), (front ? 0.045f : 0.062f) + 0.02f * random(), random() * 2.0f * PI, 0.0f});
        }

        // Rocks: a broken line on the shore, a few under water, and the spring at the top.
        for (int i = 0; i < 46; ++i) {
            const float angle = (static_cast<float>(i) + random()) / 46.0f * 2.0f * PI;
            const float reach = 0.90f + 0.20f * random();
            const float x = CENTER.x + std::cos(angle) * HALF.x * reach, z = CENTER.y + std::sin(angle) * HALF.y * reach;
            const float size = random();
            if (z > 0.7f && noise(angle * 3.0f + 5.0f, 0.5f, 67) > 0.30f) {
                Vector3 p = on(x, z);
                p.y -= 0.02f;
                m_surroundings.push_back({p, 0.07f + 0.24f * size * size * size, random() * 2.0f * PI});
            }
        }
        for (const Vector2 p: {Vector2{-1.75f, 1.35f}, {0.95f, 1.55f}, {0.55f, 3.05f}, {-1.6f, 2.7f}, {1.85f, 2.0f}}) {
            m_surroundings.push_back({on(p.x, p.y), 0.10f + 0.10f * random(), random() * 2.0f * PI});
        }
        for (const Vector2 p: {Vector2{0.02f, -2.72f}, {0.52f, -2.70f}, {0.27f, -2.95f}, {-0.22f, -2.3f}, {0.62f, -2.25f}}) {
            m_surroundings.push_back({on(p.x, p.y), 0.24f + 0.16f * random(), random() * 2.0f * PI});
        }
        // The flanks of the cliff melt into the hill behind boulders and bushes.
        for (const Vector3 p: {Vector3{-3.35f, -0.35f, 0.42f}, {3.30f, -0.40f, 0.40f}, {-4.0f, 0.1f, 0.26f}, {3.85f, 0.0f, 0.28f},
                               {-0.35f, 0.12f, 0.42f}, {-0.85f, 0.18f, 0.40f}, {0.15f, 0.02f, 0.40f}}) {
            m_surroundings.push_back({on(p.x, p.y), p.z, random() * 2.0f * PI});
        }
        for (const Vector3 p: {Vector3{-2.25f, -1.30f, 0.46f}, {2.20f, -1.45f, 0.46f}, {-2.70f, -0.95f, 0.44f}, {2.80f, -1.05f, 0.44f}, {-3.45f, -1.35f, 0.50f}, {3.45f, -1.40f, 0.48f},
                               {-2.6f, -2.1f, 0.46f}, {2.45f, -2.3f, 0.48f}, {-3.6f, -0.75f, 0.38f}, {3.75f, -0.75f, 0.38f}, {-1.1f, -2.6f, 0.36f}, {1.15f, -2.7f, 0.38f}}) {
            m_surroundings.push_back({on(p.x, p.y), p.z, random() * 2.0f * PI, true});
        }
        m_ready = true;
    }

    Matrix Pond::transformOf(const Placed &placed) {
        return MatrixMultiply(MatrixMultiply(MatrixScale(placed.scale, placed.scale, placed.scale), MatrixRotateY(placed.angle)),
                              MatrixTranslate(placed.position.x, placed.position.y, placed.position.z));
    }

    // The carps wander along slow loops, two on each one, always half a turn apart.
    std::array<Pond::Fish, 6> Pond::fishAt(const float time) const {
        std::array<Fish, 6> fish{};
        for (std::size_t i = 0; i < fish.size(); ++i) {
            const float n = static_cast<float>(i);
            const Loop &loop = LOOPS[i / 2];
            const auto along = [&](const float t) {
                const float a = loop.speed * t + 0.2f * std::sin(t * 0.23f) + PI * static_cast<float>(i % 2);
                return toWorld(loop.center.x + loop.half.x * std::cos(a) + loop.uneven.x * std::sin(a * 2.0f),
                               loop.center.y + loop.half.y * std::sin(a) + loop.uneven.y * std::sin(a * 3.0f));
            };
            constexpr float step = 0.05f;
            const Vector2 before = along(time - step), here = along(time), next = along(time + step);
            const Vector2 from = Vector2Subtract(here, before), to = Vector2Subtract(next, here);
            const float height = m_level - loop.depth + 0.015f * std::sin(time * 0.6f + n);
            const float scale = 0.075f + 0.01f * static_cast<float>(i % 3);
            // The head of the model points toward +z.
            fish[i].body = {static_cast<Item>(static_cast<int>(Item::KoiA) + static_cast<int>(i % 4)),
                            {here.x, height, here.y}, scale, std::atan2(to.x, to.y), 0.0f};

            // The body follows the curve of the path. Strong strokes, then a glide.
            const float turn = std::atan2(to.x * from.y - to.y * from.x, Vector2DotProduct(from, to));
            const float bend = 0.5f * scale * turn / std::max(Vector2Length(to), 0.0001f);
            fish[i].stroke = {time * (5.0f + 0.4f * n) + n * 2.0f, 0.024f + 0.012f * std::sin(time * 0.7f + n * 1.7f), bend};
        }
        return fish;
    }

    void Pond::drawItem(const Lighting &lighting, const Placed &placed, const float distance) const {
        const auto &model = m_models[static_cast<std::size_t>(placed.item)];
        const Matrix transform = transformOf(placed);
        if (!lighting.sees(model.bounds, transform)) {
            return;
        }
        // The cliff and the wreck are large: their light version would show at the usual distance.
        const bool large = placed.item == Item::Cliff || placed.item == Item::Wreck;
        lighting.drawModel(model.at(large && distance < 22.0f ? 0.0f : distance), transform);
    }

    void Pond::drawFish(const Lighting &lighting, const Fish &fish, const float distance) const {
        lighting.setSwim(fish.stroke);
        drawItem(lighting, fish.body, distance);
        lighting.setSwim({});
    }

    void Pond::prepare(const Lighting &lighting, const float time) const {
        const Shader lit = lighting.shader();
        const Vector2 center = toWorld(CENTER.x, CENTER.y);
        const Vector4 water = m_ready ? Vector4{center.x, m_level, center.y, HALF.x + 0.7f} : Vector4{};
        SetShaderValue(lit, GetShaderLocation(lit, "pond"), &water, SHADER_UNIFORM_VEC4);
        SetShaderValue(lit, GetShaderLocation(lit, "pondTime"), &time, SHADER_UNIFORM_FLOAT);
    }

    void Pond::drawBed(const Lighting &lighting) const {
        Material material = m_material;
        std::array<MaterialMap, 12> maps{};
        maps[MATERIAL_MAP_DIFFUSE] = {m_pebbles, WHITE, 0.0f};
        material.maps = maps.data();
        for (const Mesh &bed: m_bed) {
            lighting.drawMesh(bed, material, MatrixIdentity());
        }
    }

    // Copies the picture drawn so far: the surface shows it again, bent by the waves.
    void Pond::copyScene() const {
        const int width = GetRenderWidth(), height = GetRenderHeight();
        if (m_scene.texture.width != width || m_scene.texture.height != height) {
            if (m_scene.id != 0) {
                UnloadRenderTexture(m_scene);
            }
            m_scene = LoadRenderTexture(width, height);
            SetTextureFilter(m_scene.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(m_scene.texture, TEXTURE_WRAP_CLAMP);
        }
        constexpr int colorBuffer = 0x4000; // GL_COLOR_BUFFER_BIT
        rlDrawRenderBatchActive();
        const unsigned int target = rlGetActiveFramebuffer();
        rlBindFramebuffer(RL_READ_FRAMEBUFFER, target);
        rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, m_scene.id);
        rlBlitFramebuffer(0, 0, width, height, 0, 0, width, height, colorBuffer);
        rlEnableFramebuffer(target);
    }

    void Pond::drawSurface(const Lighting &lighting, const float time) const {
        copyScene();
        lighting.shareWith(m_waterShader);
        SetShaderValue(m_waterShader, m_waterTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        const Vector4 frame{m_origin.x, m_origin.y, std::sin(ANGLE), std::cos(ANGLE)};
        SetShaderValue(m_waterShader, m_waterFrameLoc, &frame, SHADER_UNIFORM_VEC4);
        SetShaderValueV(m_waterShader, m_waterImpactsLoc, IMPACTS.data(), SHADER_UNIFORM_VEC3, static_cast<int>(IMPACTS.size()));

        Material material = m_material;
        std::array<MaterialMap, 12> maps{};
        maps[MATERIAL_MAP_DIFFUSE] = {m_scene.texture, WHITE, 0.0f};
        material.maps = maps.data();
        material.shader = m_waterShader;
        for (const Mesh &surface: m_surface) {
            DrawMesh(surface, material, MatrixIdentity());
        }
    }

    void Pond::drawFall(const Lighting &lighting, const float time) const {
        lighting.shareWith(m_fallShader);
        SetShaderValue(m_fallShader, m_fallTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        const Matrix transform = transformOf(m_still.front());
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        for (int i = 0; i < m_fall.meshCount; ++i) {
            Material material = m_fall.materials[m_fall.meshMaterial[i]];
            material.shader = m_fallShader;
            DrawMesh(m_fall.meshes[i], material, transform);
        }
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
    }

    void Pond::draw(const Lighting &lighting, const Camera3D &camera, const float time) const {
        if (!m_ready) {
            return;
        }
        const auto away = [&](const Placed &placed) { return Vector3Distance(placed.position, camera.position); };
        for (const auto &placed: m_still) {
            const bool reed = placed.item >= Item::ReedA && placed.item <= Item::ReedC;
            lighting.setSway(reed ? 0.8f : 0.0f, time);
            drawItem(lighting, placed, away(placed));
        }
        lighting.setSway(0.0f, time);

        const Vector2 center = toWorld(CENTER.x, CENTER.y);
        if (lighting.sees({center.x, m_level, center.y}, HALF.x + 0.8f) || lighting.sees(m_brook, MatrixIdentity())) {
            lighting.setMatte(1.0f);
            drawBed(lighting);
            lighting.setMatte(0.0f);
            for (const auto &fish: fishAt(time)) {
                drawFish(lighting, fish, away(fish.body));
            }
            drawSurface(lighting, time);
            for (Placed placed: m_floating) {
                // Everything on the water rocks a little.
                placed.position.y += 0.004f * std::sin(time * 1.3f + placed.phase);
                placed.angle += 0.05f * std::sin(time * 0.35f + placed.phase);
                drawItem(lighting, placed, away(placed));
            }
        }
        drawFall(lighting, time);
    }

    void Pond::drawShadowCasters(const Lighting &lighting, const float time) const {
        if (!m_ready) {
            return;
        }
        constexpr float far = std::numeric_limits<float>::max();
        for (const auto &placed: m_still) {
            drawItem(lighting, placed, far);
        }
        for (const auto &placed: m_floating) {
            drawItem(lighting, placed, far);
        }
        for (const auto &fish: fishAt(time)) {
            drawFish(lighting, fish, far);
        }
    }

    void Pond::drawMist(const Camera3D &camera, const float time, const float night) const {
        if (!m_ready) {
            return;
        }
        const auto tint = [&](const float alpha) { return mistColor(night, alpha); };
        BeginBlendMode(BLEND_ALPHA);
        int seed = 0;
        for (const Vector3 &impact: IMPACTS) {
            const float reach = 0.45f + 0.55f * impact.z;
            for (int i = 0; i < static_cast<int>(20.0f * reach); ++i, ++seed) {
                const float life = std::fmod(time * (0.20f + 0.14f * hash01(seed, 1, 71)) + hash01(seed, 2, 71), 1.0f);
                const Vector2 p = toWorld(impact.x + (hash01(seed, 3, 71) - 0.5f) * 0.75f * reach, impact.y + 0.05f + (0.10f + 0.55f * life) * hash01(seed, 4, 71));
                const Vector3 at{p.x, m_level + 0.06f + 0.50f * reach * life, p.y};
                const Vector3 toward = Vector3Normalize(Vector3Subtract(camera.position, at));
                DrawBillboard(camera, m_puff, Vector3Add(at, Vector3Scale(toward, 0.18f)), (0.28f + 0.62f * life) * reach, tint(0.22f * std::sin(PI * life)));
            }
            // Drops thrown by the fall.
            for (int i = 0; i < static_cast<int>(70.0f * reach); ++i, ++seed) {
                const float clock = time * (1.3f + 0.7f * hash01(seed, 1, 73)) + hash01(seed, 2, 73);
                const float life = clock - std::floor(clock);
                const int turn = static_cast<int>(clock);
                const float angle = hash01(seed, turn, 79) * 2.0f * PI, speed = (0.10f + 0.36f * hash01(seed, turn, 83)) * reach;
                const float rise = (0.14f + 0.30f * hash01(seed, turn, 89)) * reach;
                const Vector2 p = toWorld(impact.x + (hash01(seed, turn, 97) - 0.5f) * 0.32f * reach + std::cos(angle) * speed * life, impact.y + std::sin(angle) * speed * life);
                const Vector3 at{p.x, m_level + rise * 4.0f * life * (1.0f - life), p.y};
                DrawBillboard(camera, m_puff, at, 0.022f + 0.022f * hash01(seed, turn, 101), tint(0.85f * (1.0f - life * life)));
            }
        }
        EndBlendMode();
    }
}
