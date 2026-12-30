#include "zioop/gui/terrain.hpp"

#include <raymath.h>
#include <rlgl.h>

import std;


namespace gui {
    float hash01(const int x, const int z, const unsigned seed) {
        unsigned h = static_cast<unsigned>(x) * 374761393u
                     + static_cast<unsigned>(z) * 668265263u
                     + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h ^= h >> 16;
        return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0x1000000u);
    }

    namespace {
        constexpr int MARGIN = 12;
        constexpr int CHUNK_CELLS = 16;
        constexpr int RESOLUTION = 8;
        constexpr float SHADOW_REACH = 7.0f;

        // Dense meadow around the arena, made of tufts and of shorter grass between them.
        constexpr int GRASS_PATCH = 2;
        constexpr int TUFTS_PER_CELL = 30;
        constexpr int BLADES_PER_TUFT = 26;
        constexpr int SHORT_BLADES_PER_CELL = 900;
        constexpr float GRASS_HEIGHT = 0.21f;
        constexpr float LAWN_LENGTH = 0.17f; // The grass of the arena is kept short, so that nothing hides in it.
        constexpr int LAWN_BLADES_PER_CELL = 2200; // Added to the short grass, inside the arena only.
        constexpr float LAWN_LIGHT = 1.75f; // Short grass lets more light through.

        constexpr float PATH_WIDTH = 0.21f; // Half of it, in cells.
        constexpr float MEDALLION_RADIUS = 0.50f;

        constexpr Vector2 CELL_SPOTS[8] = {
            {-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f},
            {0.0f, -0.5f}, {0.0f, 0.5f}, {-0.5f, 0.0f}, {0.5f, 0.0f}
        };

        float smooth(const float t) { return t * t * (3.0f - 2.0f * t); }

        float valueNoise(const float x, const float z) {
            const int x0 = static_cast<int>(std::floor(x));
            const int z0 = static_cast<int>(std::floor(z));
            const float tx = smooth(x - static_cast<float>(x0));
            const float tz = smooth(z - static_cast<float>(z0));

            const float a = hash01(x0, z0, 1337);
            const float b = hash01(x0 + 1, z0, 1337);
            const float c = hash01(x0, z0 + 1, 1337);
            const float d = hash01(x0 + 1, z0 + 1, 1337);

            return Lerp(Lerp(a, b, tx), Lerp(c, d, tx), tz);
        }

        float fbm(const float x, const float z) {
            float sum = 0.0f, amplitude = 0.5f, frequency = 1.0f;
            for (int i = 0; i < 3; ++i) {
                sum += amplitude * valueNoise(x * frequency, z * frequency);
                frequency *= 2.0f;
                amplitude *= 0.5f;
            }
            return sum / 0.875f;
        }

        float clump(const int x, const int z, const float frequency, const float offset) {
            return smooth(Clamp(
                (fbm(static_cast<float>(x) * frequency + offset,
                     static_cast<float>(z) * frequency + offset) - 0.5f) / 0.25f,
                0.0f, 1.0f));
        }

        constexpr Vector3 CampfirePosition{-2.4f, 0.0f, -2.4f};

        float bareness(const float height, const Vector3 normal) {
            const float rock = Clamp((height - 0.6f) / 1.2f, 0.0f, 1.0f);
            const float steep = Clamp((1.0f - normal.y) * 4.0f, 0.0f, 1.0f);
            return std::max(rock, steep * 0.6f);
        }

        Color shade(const Vector3 color, const float light) {
            const auto channel = [light](const float value) {
                return static_cast<unsigned char>(Clamp(value * light, 0.0f, 255.0f));
            };
            return {channel(color.x), channel(color.y), channel(color.z), 255};
        }

        bool inCampClearing(const float x, const float z) {
            const float dx = x - CampfirePosition.x;
            const float dz = z - CampfirePosition.z;
            return dx * dx + dz * dz < 3.2f * 3.2f;
        }

        // Earth trodden and burnt around the campfire: 1 at the stones, 0 in the meadow.
        float hearthAt(const float x, const float z) {
            const float distance = std::hypot(x - CampfirePosition.x, z - CampfirePosition.z);
            const float edge = 0.55f + 0.25f * valueNoise(x * 3.1f + 20.0f, z * 3.1f + 20.0f);
            return smooth(Clamp((edge - distance) / 0.35f + 0.5f, 0.0f, 1.0f));
        }

        // A film of fire: 64 pictures in one texture, see flame.fs.
        Texture2D loadFire(const std::string_view name) {
            const auto path = assetPath("fire/" + std::string(name));
            Texture2D fire = LoadTexture(path.c_str());
            if (!IsTextureValid(fire)) {
                throw std::runtime_error("Unable to load texture " + path);
            }
            GenTextureMipmaps(&fire);
            SetTextureFilter(fire, TEXTURE_FILTER_TRILINEAR);
            return fire;
        }

        float flicker(const float time, const float seed) {
            return 0.8f + 0.12f * std::sin(time * 9.0f + seed * 1.7f) + 0.08f * std::sin(time * 23.0f + seed * 3.1f);
        }
    }

    void Terrain::loadProps(const std::function<void()> &loaded) {
        const auto add = [this, &loaded](const Kind kind, const std::string &name,
                                const std::initializer_list<std::string_view> emissive = {}) {
            m_props.push_back(loadModel("nature/" + name + ".glb", emissive));
            m_kinds[static_cast<std::size_t>(kind)].push_back(m_props.size() - 1);
            loaded();
        };

        for (int i = 1; i <= 5; ++i) {
            add(Kind::Tree, "CommonTree_" + std::to_string(i));
            add(Kind::Pine, "PineTree_" + std::to_string(i));
        }
        for (int i = 1; i <= 3; ++i) {
            add(Kind::Birch, "BirchTree_" + std::to_string(i));
        }
        for (const char *name: {"Bush_1", "Bush_2", "BushBerries_1"}) {
            add(Kind::Bush, name);
        }
        for (int i = 1; i <= 7; ++i) {
            add(Kind::Rock, "Rock_" + std::to_string(i));
        }
        for (int i = 1; i <= 3; ++i) {
            add(Kind::Rock, "Rock_Moss_" + std::to_string(i));
        }
        for (const char *name: {"Grass", "Grass_2", "Grass_Short"}) {
            add(Kind::Grass, name);
        }
        for (const char *name: {"Flowers", "Plant_1", "Plant_2", "Plant_3"}) {
            add(Kind::Flower, name);
        }
        for (const char *name: {"TreeStump", "TreeStump_Moss", "WoodLog_Moss"}) {
            add(Kind::Deco, name);
        }
        add(Kind::Torch, "Torch", {"Fire"});
        add(Kind::Bonfire, "Bonfire_Lit", {"Fire"});
        for (int i = 1; i <= 3; ++i) {
            add(Kind::Fence, "Fence_" + std::to_string(i));
        }

        const auto addArena = [this, &loaded](const Kind kind, const std::string &name) {
            m_props.push_back(loadModel("recolte/" + name + ".glb"));
            m_kinds[static_cast<std::size_t>(kind)].push_back(m_props.size() - 1);
            loaded();
        };
        for (int i = 1; i <= 3; ++i) {
            addArena(Kind::Slab, "Dalle_" + std::to_string(i));
            addArena(Kind::Menhir, "Menhir_" + std::to_string(i));
        }
        addArena(Kind::Medallion, "Rosace");

        Image glow = GenImageGradientRadial(64, 64, 0.0f, WHITE, BLANK);
        m_glow = LoadTextureFromImage(glow);
        UnloadImage(glow);
        SetTextureFilter(m_glow, TEXTURE_FILTER_BILINEAR);

        m_grass.load();
        m_island.load();
        m_pond.load(loaded);
        m_fountain.load(loaded);
        m_torchFire = loadFire("torch.png");
        loaded();
        m_campFire = loadFire("campfire.png");
        loaded();
        const auto shaderPath = assetPath("shaders/flame.fs");
        m_flameShader = LoadShader(nullptr, shaderPath.c_str());
        if (!IsShaderValid(m_flameShader)) {
            throw std::runtime_error("Unable to load shader " + shaderPath);
        }
        m_flameTimeLoc = GetShaderLocation(m_flameShader, "time");
    }

    float Terrain::outsideDistance(const float x, const float z) const {
        const float maxX = static_cast<float>(m_width) - 0.5f;
        const float maxZ = static_cast<float>(m_height) - 0.5f;
        const float dx = std::max({-0.5f - x, 0.0f, x - maxX});
        const float dz = std::max({-0.5f - z, 0.0f, z - maxZ});
        return std::hypot(dx, dz);
    }

    float Terrain::heightAt(const float x, const float z) const {
        // The ground bends down a little at the edge of the island.
        const float bend = m_island.inside(x, z);
        return m_island.shape(x, z, m_pond.shape(x, z, naturalHeightAt(x, z)))
               - (bend < 0.7f ? 0.20f * smooth(Clamp(1.0f - bend / 0.7f, 0.0f, 1.0f)) : 0.0f);
    }

    float Terrain::naturalHeightAt(const float x, const float z) const {
        float noise = fbm(x * 0.15f, z * 0.15f);
        if (hasFountain()) {
            // The ground was levelled for the medallion and the fountain.
            const Vector2 center = arenaCenter();
            const float distance = std::hypot(x - center.x, z - center.y);
            if (distance < 1.3f) {
                noise = Lerp(fbm(center.x * 0.15f, center.y * 0.15f), noise, smooth(Clamp((distance - 0.65f) / 0.65f, 0.0f, 1.0f)));
            }
        }
        const float hills = smooth(Clamp(outsideDistance(x, z) / 10.0f, 0.0f, 1.0f));
        const float amplitude = 0.5f + 2.0f * hills;

        return noise * amplitude;
    }

    Vector3 Terrain::normalAt(const float x, const float z) const {
        constexpr float e = 0.1f;
        const float dhdx = (heightAt(x + e, z) - heightAt(x - e, z)) / (2.0f * e);
        const float dhdz = (heightAt(x, z + e) - heightAt(x, z - e)) / (2.0f * e);
        return Vector3Normalize({-dhdx, 1.0f, -dhdz});
    }

    // Always a corner between four cells: nobody ever stands there. On an odd board, it is half a cell away from the exact middle.
    Vector2 Terrain::arenaCenter() const {
        const auto middle = [](const std::size_t cells) { return static_cast<float>(cells / 2) - 0.5f + (cells % 2 == 1 ? 1.0f : 0.0f); };
        return {middle(m_width), middle(m_height)};
    }

    bool Terrain::hasFountain() const {
        return std::min(m_width, m_height) >= 4;
    }

    std::optional<scene::Obstacle> Terrain::obstacle() const {
        constexpr float monster = 0.20f; // Half of its width.
        return hasFountain() ? std::optional(scene::Obstacle{arenaCenter(), Fountain::RADIUS + monster}) : std::nullopt;
    }

    // Room enough for the circle of old stones.
    bool Terrain::hasCircle() const {
        return std::min(m_width, m_height) >= 7;
    }

    // Distance between a path and the straight line it follows. The paths go from the center to the four sides.
    float Terrain::pathLine(const int side, const float along) const {
        const float phase = static_cast<float>(side) * 37.0f;
        const float far = smooth(Clamp((along - 1.9f) / 1.6f, 0.0f, 1.0f));
        return far * (0.46f * (valueNoise(along * 0.55f + phase, 4.5f) - 0.5f)
                      + 0.15f * std::sin(along * 1.25f + phase));
    }

    // 1 on a path of trodden earth, 0 beside it.
    float Terrain::pathAt(const float x, const float z) const {
        const Vector2 center = arenaCenter();
        const float dx = x - center.x, dz = z - center.y;
        const float ragged = 0.10f * (valueNoise(x * 3.1f + 51.0f, z * 3.1f + 51.0f) - 0.5f);
        const auto edge = [&](const float distance, const float width) {
            return smooth(Clamp((width - distance) / 0.12f + 0.5f, 0.0f, 1.0f));
        };

        float path = 0.0f;
        for (int side = 0; side < 4; ++side) {
            const float forward = side < 2 ? dx : dz;
            const float along = side % 2 == 0 ? forward : -forward;
            const float across = side < 2 ? dz : dx;
            if (along > 0.0f) {
                path = std::max(path, edge(std::abs(across - pathLine(side, along)) + ragged, PATH_WIDTH));
            }
        }
        if (hasFountain()) {
            path = std::max(path, edge(std::hypot(dx, dz) + ragged * 2.0f, MEDALLION_RADIUS + 0.22f));
        }
        return path;
    }

    // Short grass inside the arena: worn on the paths and around the harvest spots.
    float Terrain::lawnAt(const float x, const float z) const {
        const float distance = std::hypot(x - std::round(x), z - std::round(z));
        const float wear = 0.14f + 0.18f * valueNoise(x * 2.3f + 90.0f, z * 2.3f + 90.0f);
        const float worn = outsideDistance(x, z) > 0.0f ? 0.0f : 0.7f * smooth(Clamp((wear - distance) / 0.14f + 0.5f, 0.0f, 1.0f));
        // No blade under the props: it would poke through the water or the slabs.
        const float bare = outsideDistance(x, z) > 0.0f ? 0.0f : smooth(Clamp((0.17f - distance) / 0.06f, 0.0f, 1.0f));
        const float thin = 0.3f * smooth(Clamp((fbm(x * 0.8f + 140.0f, z * 0.8f + 140.0f) - 0.55f) / 0.2f, 0.0f, 1.0f));
        return (1.0f - pathAt(x, z)) * (1.0f - worn) * (1.0f - thin) * (1.0f - bare);
    }

    float Terrain::meadowAt(const float x, const float z, const float bare) const {
        const float outside = outsideDistance(x, z);
        const float wild = smooth(Clamp((outside - 0.2f) / 1.5f, 0.0f, 1.0f));
        const float lawn = outside < 1.7f ? lawnAt(x, z) * 0.85f : 0.0f;
        return std::max(wild, lawn)
               * (1.0f - bare * (1.0f - 0.75f * m_pond.moss(x, z)))
               * (1.0f - hearthAt(x, z))
               * m_pond.meadow(x, z)
               * smooth(Clamp((m_island.brook(x, z) - 0.40f) / 0.25f, 0.0f, 1.0f))
               * (0.75f + 0.25f * fbm(x * 0.4f + 77.0f, z * 0.4f + 77.0f));
    }

    Mesh Terrain::buildChunk(const int cx0, const int cz0,
                             const int cellsX, const int cellsZ) const {
        const int quadsX = cellsX * RESOLUTION;
        const int quadsZ = cellsZ * RESOLUTION;
        const int vx = quadsX + 1;
        const int vz = quadsZ + 1;

        Mesh mesh{};
        mesh.vertexCount = vx * vz;
        mesh.triangleCount = quadsX * quadsZ * 2;

        mesh.vertices = static_cast<float *>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
        mesh.normals = static_cast<float *>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
        mesh.texcoords = static_cast<float *>(MemAlloc(mesh.vertexCount * 2 * sizeof(float)));
        mesh.colors = static_cast<unsigned char *>(MemAlloc(mesh.vertexCount * 4));
        mesh.indices = static_cast<unsigned short *>(
            MemAlloc(mesh.triangleCount * 3 * sizeof(unsigned short)));

        const float originX = static_cast<float>(cx0) - 0.5f;
        const float originZ = static_cast<float>(cz0) - 0.5f;
        constexpr float step = 1.0f / RESOLUTION;

        for (int j = 0; j < vz; ++j) {
            for (int i = 0; i < vx; ++i) {
                const int idx = j * vx + i;
                const auto [x, z] = m_island.hold(originX + static_cast<float>(i) * step, originZ + static_cast<float>(j) * step);
                const float y = heightAt(x, z);

                mesh.vertices[idx * 3 + 0] = x;
                mesh.vertices[idx * 3 + 1] = y;
                mesh.vertices[idx * 3 + 2] = z;

                const Vector3 n = normalAt(x, z);

                mesh.normals[idx * 3 + 0] = n.x;
                mesh.normals[idx * 3 + 1] = n.y;
                mesh.normals[idx * 3 + 2] = n.z;

                mesh.texcoords[idx * 2 + 0] = x + 0.5f;
                mesh.texcoords[idx * 2 + 1] = z + 0.5f;

                const float soot = 1.0f - 0.45f * hearthAt(x, z);
                const float variation = soot * (0.88f + 0.2f * fbm(x * 0.6f + 31.0f, z * 0.6f + 31.0f));
                const float bare = bareness(y, n);
                const float meadow = meadowAt(x, z, bare);

                const Vector3 dirt{235.0f, 240.0f, 220.0f};
                // Dark green under the meadow, like the shade at the foot of the blades.
                const Vector3 meadowShade{58.0f, 112.0f, 40.0f}, lawnShade{112.0f, 200.0f, 66.0f};
                const Vector3 grass = Vector3Lerp(lawnShade, meadowShade, Clamp(outsideDistance(x, z) / 1.2f, 0.0f, 1.0f));
                const Vector3 damp{120.0f, 250.0f, 200.0f};
                const Vector3 earth = Vector3Lerp(dirt, damp, std::max(m_pond.moss(x, z), 0.75f * smooth(Clamp(1.4f - m_island.brook(x, z), 0.0f, 1.0f))));
                const Vector3 tint = Vector3Scale(Vector3Lerp(earth, grass, std::min(meadow * 1.3f, 1.0f)), variation);

                mesh.colors[idx * 4 + 0] = static_cast<unsigned char>(Clamp(tint.x * Lerp(1.0f, 0.85f, bare), 0.0f, 255.0f));
                mesh.colors[idx * 4 + 1] = static_cast<unsigned char>(Clamp(tint.y * Lerp(1.0f, 0.75f, bare), 0.0f, 255.0f));
                mesh.colors[idx * 4 + 2] = static_cast<unsigned char>(Clamp(tint.z * Lerp(1.0f, 0.70f, bare), 0.0f, 255.0f));
                mesh.colors[idx * 4 + 3] = 255;
            }
        }

        int t = 0;
        for (int j = 0; j < quadsZ; ++j) {
            for (int i = 0; i < quadsX; ++i) {
                const float quadX = originX + (static_cast<float>(i) + 0.5f) * step, quadZ = originZ + (static_cast<float>(j) + 0.5f) * step;
                if (m_island.inside(quadX, quadZ) < -2.0f * step) {
                    continue; // In the void.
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

    Mesh Terrain::buildIslet(const Island::Islet &islet) const {
        constexpr int columns = 128, rings = 40;
        Mesh mesh{};
        mesh.vertexCount = (columns + 1) * (rings + 1);
        mesh.triangleCount = columns * rings * 2;
        const auto count = static_cast<unsigned>(mesh.vertexCount);
        mesh.vertices = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
        mesh.normals = static_cast<float *>(MemAlloc(count * 3 * sizeof(float)));
        mesh.texcoords = static_cast<float *>(MemAlloc(count * 2 * sizeof(float)));
        mesh.colors = static_cast<unsigned char *>(MemAlloc(count * 4));
        mesh.indices = static_cast<unsigned short *>(MemAlloc(static_cast<unsigned>(mesh.triangleCount) * 3 * sizeof(unsigned short)));
        int t = 0;
        for (int j = 0; j <= rings; ++j) {
            for (int i = 0; i <= columns; ++i) {
                const int v = j * (columns + 1) + i;
                const float angle = static_cast<float>(i % columns) / columns * 2.0f * PI;
                const float r = Island::edgeOf(islet, angle) * static_cast<float>(j) / rings;
                const float x = std::cos(angle) * r, z = std::sin(angle) * r;
                constexpr float e = 0.05f;
                const Vector3 n = Vector3Normalize({Island::topOf(islet, x - e, z) - Island::topOf(islet, x + e, z), 2.0f * e,
                                                    Island::topOf(islet, x, z - e) - Island::topOf(islet, x, z + e)});
                std::ranges::copy(std::array{islet.position.x + x, Island::topOf(islet, x, z), islet.position.z + z}, mesh.vertices + v * 3);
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

    void Terrain::dressIslets() {
        const auto put = [this](const Kind kind, const float roll, const Vector3 position, const float height, const Matrix &rotation) {
            const auto &variants = m_kinds[static_cast<std::size_t>(kind)];
            const auto index = variants[static_cast<std::size_t>(roll * static_cast<float>(variants.size())) % variants.size()];
            const auto &bounds = m_props[index].bounds;
            const float scale = height / std::max(bounds.max.y - bounds.min.y, 0.0001f);
            m_instances.push_back({
                .prop = index,
                .transform = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(0.0f, -bounds.min.y, 0.0f), MatrixScale(scale, scale, scale)), rotation),
                                            MatrixTranslate(position.x, position.y, position.z)),
                .castsShadow = false
            });
        };
        for (const auto &islet: m_island.islets()) {
            m_chunks.push_back(buildIslet(islet));
            const int s = static_cast<int>(islet.seed);
            const auto on = [&](const int i, const float reach) {
                const float angle = (static_cast<float>(i) * 0.38f + hash01(s, i, 1001)) * 2.0f * PI;
                const float r = Island::edgeOf(islet, angle) * reach;
                const float x = std::cos(angle) * r, z = std::sin(angle) * r;
                return Vector3{islet.position.x + x, Island::topOf(islet, x, z) - 0.03f, islet.position.z + z};
            };
            const int trees = islet.radius > 2.1f ? 3 : 1;
            for (int i = 0; i < trees; ++i) {
                put(hash01(s, i, 1003) < 0.55f ? Kind::Pine : Kind::Tree, hash01(s, i, 1005), on(i, i == 0 ? 0.12f : 0.55f),
                    (i == 0 ? 2.1f : 1.4f) + 0.6f * hash01(s, i, 1007), MatrixRotateY(hash01(s, i, 1009) * 6.0f));
            }
            for (int i = 0; i < 6; ++i) {
                put(i % 2 == 0 ? Kind::Rock : Kind::Bush, hash01(s, i, 1011), on(i + 7, 0.35f + 0.45f * hash01(s, i, 1013)),
                    0.2f + 0.35f * hash01(s, i, 1015), MatrixRotateY(hash01(s, i, 1017) * 6.0f));
            }

            std::vector<Blade> blades;
            for (int i = 0; i < static_cast<int>(3000.0f * islet.radius * islet.radius); ++i) {
                const float angle = hash01(i, s, 1019) * 2.0f * PI;
                const float r = Island::edgeOf(islet, angle) * std::sqrt(hash01(i, s, 1021)) * 0.99f;
                const float x = std::cos(angle) * r, z = std::sin(angle) * r;
                const float light = 0.75f + 0.4f * hash01(i, s, 1023);
                Blade blade{
                    .root = {islet.position.x + x, Island::topOf(islet, x, z) - 0.006f, islet.position.z + z},
                    .height = GRASS_HEIGHT * (0.4f + 0.8f * hash01(i, s, 1025)),
                    .angle = hash01(i, s, 1027) * 2.0f * PI,
                    .bend = 0.2f + 0.6f * hash01(i, s, 1029),
                    .width = 0.005f + 0.004f * hash01(i, s, 1031),
                    .seed = hash01(i, s, 1033),
                    .slope = {},
                    .tone = shade(Vector3Lerp({40.0f, 72.0f, 30.0f}, {84.0f, 110.0f, 44.0f}, fbm(x * 0.8f + 30.0f, z * 0.8f + 30.0f)), light)
                };
                blade.tone.a = Blade::Leaf;
                blades.push_back(blade);
            }
            m_grass.plant(blades, islet.position, islet.radius * 1.5f);
        }

        // Loose stones around the big island and under it.
        const Vector2 center = arenaCenter();
        const Vector3 fall = m_island.stream().back();
        for (int i = 0; i < 70; ++i) {
            const float angle = (static_cast<float>(i) + hash01(i, 1, 1041)) / 70.0f * 2.0f * PI;
            const float down = hash01(i, 2, 1041);
            const float far = m_island.reach(angle) + 2.5f + 6.0f * hash01(i, 3, 1041) - 9.0f * down * down;
            const Vector2 spot{center.x + std::cos(angle) * far, center.y + std::sin(angle) * far};
            if (Vector2Distance(spot, {fall.x, fall.z}) < 7.0f) {
                continue; // Not in the waterfall.
            }
            const float size = hash01(i, 4, 1041);
            const Matrix rotation = MatrixRotateXYZ({(hash01(i, 5, 1041) - 0.5f) * 0.9f, hash01(i, 6, 1041) * 6.0f, (hash01(i, 7, 1041) - 0.5f) * 0.9f});
            put(Kind::Rock, hash01(i, 8, 1041), {spot.x, 0.6f - 13.0f * down, spot.y},
                0.12f + 1.1f * size * size * size, rotation);
        }
    }

    void Terrain::growGrass(const int cx0, const int cz0) {
        struct Ground {
            float height;
            Vector2 slope; // Horizontal part of the normal.
            float meadow;
            float tall;
            float dry;
            float room; // 0 against a rock, 1 in the open.
            float length; // Short in the arena, 1 in the meadow.
        };
        struct Tuft {
            Vector2 center;
            Ground ground;
            float height;
            float angle;
            float spread;
            float warmth;
        };

        // The ground is sampled on the same grid as the terrain mesh, so the blades sit exactly on it.
        constexpr int quads = GRASS_PATCH * RESOLUTION;
        constexpr int side = quads + 1;
        const float originX = static_cast<float>(cx0) - 0.5f;
        const float originZ = static_cast<float>(cz0) - 0.5f;

        std::array<Ground, side * side> grid{};
        bool empty = true, lawn = false;
        float lowest = std::numeric_limits<float>::max(), highest = std::numeric_limits<float>::lowest();
        for (int j = 0; j < side; ++j) {
            for (int i = 0; i < side; ++i) {
                const float x = originX + static_cast<float>(i) / RESOLUTION;
                const float z = originZ + static_cast<float>(j) / RESOLUTION;
                const float height = heightAt(x, z);
                const Vector3 normal = normalAt(x, z);
                const float meadow = meadowAt(x, z, bareness(height, normal) * 0.7f);
                grid[j * side + i] = {
                    height, {normal.x, normal.z}, meadow,
                    smooth(Clamp((fbm(x * 0.55f + 210.0f, z * 0.55f + 210.0f) - 0.3f) / 0.4f, 0.0f, 1.0f)),
                    fbm(x * 0.30f + 340.0f, z * 0.30f + 340.0f),
                    1.0f,
                    Lerp(LAWN_LENGTH, 1.0f, smooth(Clamp((outsideDistance(x, z) - 0.15f) / 1.1f, 0.0f, 1.0f)))
                };
                lowest = std::min(lowest, height);
                highest = std::max(highest, height);
                empty = empty && meadow < 0.05f;
                lawn = lawn || grid[j * side + i].length < 0.5f;
            }
        }
        if (empty) {
            return;
        }

        // Only the obstacles close to this patch matter for its blades.
        const Vector2 middle{originX + GRASS_PATCH * 0.5f, originZ + GRASS_PATCH * 0.5f};
        std::vector<Footprint> obstacles;
        for (const auto &footprint: m_footprints) {
            if (distanceTo(footprint, middle) < footprint.radius + GRASS_PATCH) {
                obstacles.push_back(footprint);
            }
        }

        std::minstd_rand engine(1u + static_cast<unsigned>(hash01(cx0, cz0, 907) * 1.0e6f));
        const auto random = [&] {
            return static_cast<float>(engine() - 1u) / static_cast<float>(std::minstd_rand::modulus - 1u);
        };

        const Vector2 limit{
            std::min(static_cast<float>(GRASS_PATCH), static_cast<float>(m_width) + MARGIN - 0.5f - originX),
            std::min(static_cast<float>(GRASS_PATCH), static_cast<float>(m_height) + MARGIN - 0.5f - originZ)
        };

        // Chooses a free spot, or nothing where the ground is bare or taken by a rock.
        const auto pick = [&]() -> std::optional<std::pair<Vector2, Ground>> {
            const Vector2 local{random() * GRASS_PATCH, random() * GRASS_PATCH};
            if (local.x > limit.x || local.y > limit.y) {
                return std::nullopt; // The last patches are wider than the ground that is left.
            }
            const float u = local.x * RESOLUTION, v = local.y * RESOLUTION;
            const int i = std::min(static_cast<int>(u), quads - 1);
            const int j = std::min(static_cast<int>(v), quads - 1);
            const float tx = u - static_cast<float>(i);
            const float tz = v - static_cast<float>(j);
            const Ground &a = grid[j * side + i], &b = grid[j * side + i + 1];
            const Ground &c = grid[(j + 1) * side + i], &d = grid[(j + 1) * side + i + 1];
            const float wa = (1.0f - tx) * (1.0f - tz), wb = tx * (1.0f - tz), wc = (1.0f - tx) * tz, wd = tx * tz;

            Ground ground{
                a.height * wa + b.height * wb + c.height * wc + d.height * wd,
                {
                    a.slope.x * wa + b.slope.x * wb + c.slope.x * wc + d.slope.x * wd,
                    a.slope.y * wa + b.slope.y * wb + c.slope.y * wc + d.slope.y * wd
                },
                a.meadow * wa + b.meadow * wb + c.meadow * wc + d.meadow * wd,
                a.tall * wa + b.tall * wb + c.tall * wc + d.tall * wd,
                a.dry * wa + b.dry * wb + c.dry * wc + d.dry * wd,
                1.0f,
                a.length * wa + b.length * wb + c.length * wc + d.length * wd
            };
            if (random() > ground.meadow * 4.0f) {
                return std::nullopt;
            }

            const Vector2 spot{originX + local.x, originZ + local.y};
            if (m_island.inside(spot.x, spot.y) < 0.03f) {
                return std::nullopt;
            }
            float clearance = 1.0f;
            for (const auto &obstacle: obstacles) {
                clearance = std::min(clearance, distanceTo(obstacle, spot) - obstacle.radius * 0.75f);
            }
            if (clearance < 0.0f) {
                return std::nullopt;
            }
            ground.room = Lerp(0.5f, 1.0f, std::min(clearance / 0.4f, 1.0f));
            return std::pair{spot, ground};
        };

        const auto greenAt = [](const float warmth, const float light) {
            constexpr Vector3 deep{36.0f, 68.0f, 30.0f}, fresh{72.0f, 102.0f, 38.0f}, pale{118.0f, 126.0f, 60.0f};
            const float t = Clamp(warmth, 0.0f, 1.0f) * 2.0f;
            return shade(t < 1.0f ? Vector3Lerp(deep, fresh, t) : Vector3Lerp(fresh, pale, t - 1.0f), light);
        };

        std::vector<Tuft> tufts;
        tufts.reserve(GRASS_PATCH * GRASS_PATCH * TUFTS_PER_CELL);
        for (int k = 0; k < GRASS_PATCH * GRASS_PATCH * TUFTS_PER_CELL; ++k) {
            if (const auto found = pick()) {
                const auto &[spot, ground] = *found;
                tufts.push_back({
                    .center = spot,
                    .ground = ground,
                    .height = GRASS_HEIGHT * ground.length * (0.7f + 0.6f * ground.tall) * ground.room * (0.7f + 0.5f * random())
                              * Lerp(0.55f, 1.0f, std::min(ground.meadow * 1.3f, 1.0f)),
                    .angle = random() * 2.0f * PI,
                    .spread = 0.035f + 0.05f * random(),
                    .warmth = ground.dry * 0.8f + (random() - 0.5f) * 0.45f
                });
            }
        }

        // One blade of every tuft at a time: a far patch drawn with half of its blades still has all its tufts.
        std::vector<Blade> blades;
        blades.reserve(GRASS_PATCH * GRASS_PATCH * (TUFTS_PER_CELL * BLADES_PER_TUFT + SHORT_BLADES_PER_CELL
                                                     + (lawn ? LAWN_BLADES_PER_CELL : 0)));
        const int shortBlades = SHORT_BLADES_PER_CELL + (lawn ? LAWN_BLADES_PER_CELL : 0);
        for (int round = 0; round < BLADES_PER_TUFT; ++round) {
            for (const Tuft &tuft: tufts) {
                const float around = random() * 2.0f * PI;
                const float out = std::sqrt(random());
                const Vector2 offset{std::cos(around) * out * tuft.spread, std::sin(around) * out * tuft.spread};
                const Vector2 slope = tuft.ground.slope;
                const float drop = (slope.x * offset.x + slope.y * offset.y)
                                   / std::sqrt(std::max(0.1f, 1.0f - slope.x * slope.x - slope.y * slope.y));

                Blade blade{
                    .root = {tuft.center.x + offset.x, tuft.ground.height - drop - 0.006f, tuft.center.y + offset.y},
                    .height = tuft.height * (0.65f + 0.5f * random()) * (1.1f - 0.3f * out),
                    // The outer blades fall outward, the ones in the middle stand up.
                    .angle = random() < 0.75f ? around + (random() - 0.5f) * 1.2f : tuft.angle + random() - 0.5f,
                    .bend = 0.12f + 0.45f * out * random() + 0.25f * random(),
                    .width = (0.0032f + 0.0028f * random()) * Lerp(0.70f, 1.0f, tuft.ground.length),
                    .seed = random(),
                    .slope = slope,
                    .tone = greenAt(tuft.warmth + (random() - 0.5f) * 0.25f, (0.88f + 0.24f * random()) * Lerp(LAWN_LIGHT, 1.0f, tuft.ground.length))
                };

                const float roll = random();
                const bool open = tuft.ground.room > 0.8f && tuft.ground.length > 0.6f;
                if (roll < 0.03f + 0.09f * tuft.ground.dry) {
                    blade.tone = shade({140.0f, 126.0f, 70.0f}, 0.8f + 0.3f * random()); // Dry blade.
                } else if (open && roll > 0.985f - 0.02f * tuft.ground.dry) {
                    blade.height = tuft.height * (1.35f + 0.35f * random());
                    blade.bend = 0.12f + 0.2f * random();
                    blade.width = 0.0032f;
                    blade.tone = shade({150.0f, 142.0f, 80.0f}, 0.9f + 0.2f * random());
                    blade.tone.a = Blade::SeedHead;
                    blades.push_back(blade);
                    continue;
                }
                blade.tone.a = Blade::Leaf;
                blades.push_back(blade);
            }

            for (int k = 0; k < GRASS_PATCH * GRASS_PATCH * shortBlades / BLADES_PER_TUFT; ++k) {
                const auto found = pick();
                if (!found) {
                    continue;
                }
                const auto &[spot, ground] = *found;
                if (k >= GRASS_PATCH * GRASS_PATCH * SHORT_BLADES_PER_CELL / BLADES_PER_TUFT && ground.length > 0.5f) {
                    continue; // The extra blades are for the lawn.
                }
                Blade blade{
                    .root = {spot.x, ground.height - 0.006f, spot.y},
                    .height = GRASS_HEIGHT * Lerp(0.18f, 1.0f, ground.length) * (0.35f + 0.4f * random()) * Lerp(0.6f, 1.0f, ground.room),
                    .angle = random() * 2.0f * PI,
                    .bend = 0.3f + 0.6f * random(),
                    .width = (0.0038f + 0.0027f * random()) * Lerp(0.62f, 1.0f, ground.length),
                    .seed = random(),
                    .slope = ground.slope,
                    .tone = greenAt(ground.dry * 0.8f + (random() - 0.5f) * 0.4f, (0.75f + 0.2f * random()) * Lerp(LAWN_LIGHT, 1.0f, ground.length))
                };

                // Small wild flowers grow in colonies, one color per colony.
                const float colony = valueNoise(spot.x * 0.7f + 610.0f, spot.y * 0.7f + 610.0f);
                if (ground.room > 0.7f && colony > 0.62f && random() < Lerp(0.014f, 0.035f, ground.length)) {
                    const float family = valueNoise(spot.x * 0.25f + 820.0f, spot.y * 0.25f + 820.0f) + (random() - 0.5f) * 0.12f;
                    blade.height = GRASS_HEIGHT * Lerp(0.35f, 1.0f, ground.length) * (0.8f + 0.55f * random());
                    blade.bend = 0.1f + 0.2f * random();
                    blade.width = 0.0022f;
                    blade.tone.a = Blade::Leaf;
                    blades.push_back(blade); // The stem.
                    blade.width = 0.011f + 0.006f * random();
                    blade.tone = family < 0.42f ? Color{238, 206, 74, 255}
                                 : family < 0.58f ? Color{240, 238, 228, 255}
                                 : Color{132, 88, 196, 255};
                    blade.tone.a = Blade::Flower;
                    blades.push_back(blade);
                    continue;
                }
                blade.tone.a = Blade::Leaf;
                blades.push_back(blade);
            }
        }

        const float middleHeight = (lowest + highest) * 0.5f + GRASS_HEIGHT * 0.5f;
        const float radius = std::hypot(GRASS_PATCH * 0.72f, (highest - lowest) * 0.5f) + GRASS_HEIGHT * 2.0f;
        m_grass.plant(blades, {middle.x, middleHeight, middle.y}, radius);
    }

    bool Terrain::ensure(const std::size_t width, const std::size_t height,
                         const Texture2D texture) {
        if (width == 0 || height == 0) {
            return false;
        }
        if (width == m_width && height == m_height && !m_chunks.empty()) {
            return false;
        }

        clearChunks();
        m_width = width;
        m_height = height;

        m_material = LoadMaterialDefault();
        SetMaterialTexture(&m_material, MATERIAL_MAP_DIFFUSE, texture);

        m_pond.settle(width, height, [this](const float x, const float z) { return naturalHeightAt(x, z); });
        m_island.settle(width, height);
        m_island.pour(m_pond.outlet(), m_pond.level());

        const int endX = static_cast<int>(width) + MARGIN;
        const int endZ = static_cast<int>(height) + MARGIN;

        for (int cz = -MARGIN; cz < endZ; cz += CHUNK_CELLS) {
            for (int cx = -MARGIN; cx < endX; cx += CHUNK_CELLS) {
                m_chunks.push_back(buildChunk(
                    cx, cz,
                    std::min(CHUNK_CELLS, endX - cx),
                    std::min(CHUNK_CELLS, endZ - cz)));
            }
        }

        m_pond.build([this](const float x, const float z) { return heightAt(x, z); }, m_island.stream(),
                     [this](const float x, const float z) { return m_island.brook(x, z); });
        m_island.build([this](const float x, const float z) { return heightAt(x, z); });
        scatter();
        dressIslets();

        for (int cz = -MARGIN; cz < endZ; cz += GRASS_PATCH) {
            for (int cx = -MARGIN; cx < endX; cx += GRASS_PATCH) {
                growGrass(cx, cz);
            }
        }
        return true;
    }

    float Terrain::distanceTo(const Footprint &footprint, const Vector2 position) {
        const Vector2 segment = Vector2Subtract(footprint.to, footprint.from);
        const float lengthSqr = Vector2LengthSqr(segment);
        const float t = lengthSqr > 0.0f
                            ? Clamp(Vector2DotProduct(Vector2Subtract(position, footprint.from), segment) / lengthSqr, 0.0f, 1.0f)
                            : 0.0f;
        return Vector2Distance(position, Vector2Add(footprint.from, Vector2Scale(segment, t)));
    }

    bool Terrain::blocked(const Vector2 position, const float radius) const {
        return std::ranges::any_of(m_footprints, [&](const Footprint &footprint) {
            return distanceTo(footprint, position) < radius + footprint.radius;
        });
    }

    bool Terrain::place(
        const Kind kind,
        const float roll,
        const Vector3 position,
        const float height,
        const float angle
    ) {
        const auto &variants = m_kinds[static_cast<std::size_t>(kind)];
        if (variants.empty()) {
            return false;
        }

        const auto index = variants[static_cast<std::size_t>(roll * static_cast<float>(variants.size())) % variants.size()];
        const auto &bounds = m_props[index].bounds;
        const float modelHeight = std::max(bounds.max.y - bounds.min.y, 0.0001f);
        return placeScaled(kind, index, position, height / modelHeight, angle);
    }

    bool Terrain::placeScaled(
        const Kind kind,
        const std::size_t index,
        const Vector3 position,
        const float scale,
        const float angle
    ) {
        const auto &bounds = m_props[index].bounds;
        const float halfWidth = std::max(bounds.max.x - bounds.min.x, bounds.max.z - bounds.min.z) * 0.5f * scale;

        float footprint = 0.0f;
        bool solid = true;
        bool castsShadow = true;
        switch (kind) {
            case Kind::Tree:
            case Kind::Birch:
            case Kind::Pine: footprint = halfWidth * 0.3f; break;
            case Kind::Rock: footprint = halfWidth * 0.85f; break;
            case Kind::Bush: footprint = halfWidth * 0.8f; break;
            case Kind::Deco: footprint = halfWidth * 0.7f; break;
            case Kind::Torch: footprint = std::max(halfWidth, 0.08f); break;
            case Kind::Bonfire: footprint = halfWidth; break;
            case Kind::Fence: solid = false; break;
            case Kind::Slab: footprint = halfWidth * 0.85f; castsShadow = false; break;
            case Kind::Menhir: footprint = halfWidth * 0.7f; break;
            case Kind::Medallion: footprint = halfWidth; castsShadow = false; break;
            case Kind::Grass:
            case Kind::Flower:
                footprint = halfWidth * 0.4f;
                solid = false;
                castsShadow = false;
                break;
            case Kind::Count: break;
        }

        const Vector2 center{position.x, position.z};
        const bool structure = kind == Kind::Torch || kind == Kind::Bonfire || kind == Kind::Fence
                               || kind == Kind::Medallion;
        const float room = m_island.inside(center.x, center.y);
        if (room < (kind == Kind::Tree || kind == Kind::Birch || kind == Kind::Pine ? 1.0f : halfWidth + 0.15f)) {
            return false; // Too close to the void.
        }
        if (!structure && blocked(center, footprint)) {
            return false;
        }
        if (solid) {
            m_footprints.push_back({center, center, footprint});
        }

        const bool paving = kind == Kind::Slab || kind == Kind::Medallion;
        // Old paving has sunk into the earth, so the monsters walk on it and not in it.
        const float ground = heightAt(position.x, position.z)
                             - (kind == Kind::Medallion ? 0.007f : paving ? 0.004f : 0.0f);
        Matrix rotation = MatrixRotateY(angle);
        if (kind == Kind::Rock || kind == Kind::Deco || paving) {
            // Lay rocks and logs flat on the slope, otherwise one side hangs in the air.
            constexpr Vector3 up{0.0f, 1.0f, 0.0f};
            const Quaternion tilt = QuaternionFromVector3ToVector3(up, normalAt(position.x, position.z));
            rotation = MatrixMultiply(rotation, QuaternionToMatrix(tilt));
        }
        const Matrix transform = MatrixMultiply(
            MatrixMultiply(MatrixScale(scale, scale, scale), rotation),
            MatrixTranslate(position.x, ground - bounds.min.y * scale, position.z)
        );

        m_instances.push_back({
            .prop = index,
            .transform = transform,
            .castsShadow = castsShadow && outsideDistance(position.x, position.z) < SHADOW_REACH,
            .sways = kind == Kind::Grass || kind == Kind::Flower
        });
        return true;
    }

    void Terrain::surroundWithFence() {
        const auto &variants = m_kinds[static_cast<std::size_t>(Kind::Fence)];
        if (variants.empty()) {
            return;
        }

        constexpr float gap = 0.2f;
        constexpr float targetLength = 0.5f;
        constexpr float modelLength = 2.43f; // From one post to the next: the rails go a little further.

        const float minX = -0.5f - gap;
        const float minZ = -0.5f - gap;
        const float maxX = static_cast<float>(m_width) - 0.5f + gap;
        const float maxZ = static_cast<float>(m_height) - 0.5f + gap;

        const auto side = [&](const Vector3 from, const Vector3 to, const float angle) {
            const float length = Vector3Distance(from, to);
            const int count = std::max(1, static_cast<int>(std::ceil(length / targetLength)));
            const float segment = length / static_cast<float>(count);
            const float scale = segment / modelLength;
            const Vector3 direction = Vector3Normalize(Vector3Subtract(to, from));

            // One post at the start of every segment. The last rails end on the first post of the next side.
            for (int i = 0; i < count; ++i) {
                const Vector3 post = Vector3Add(from, Vector3Scale(direction, static_cast<float>(i) * segment));
                const float roll = hash01(static_cast<int>(post.x * 10.0f), static_cast<int>(post.z * 10.0f), 409);
                const auto variant = static_cast<std::size_t>(roll * static_cast<float>(variants.size())) % variants.size();
                placeScaled(Kind::Fence, variants[variant], post, scale, angle);
            }
            m_footprints.push_back({{from.x, from.z}, {to.x, to.z}, 0.06f});
        };

        side({minX, 0.0f, minZ}, {maxX, 0.0f, minZ}, 0.0f);
        side({maxX, 0.0f, maxZ}, {minX, 0.0f, maxZ}, PI);
        side({minX, 0.0f, maxZ}, {minX, 0.0f, minZ}, PI / 2.0f);
        side({maxX, 0.0f, minZ}, {maxX, 0.0f, maxZ}, -PI / 2.0f);
    }

    void Terrain::addFlame(const Kind kind, const Vector3 position, const float height, const float angle) {
        if (!place(kind, 0.0f, position, height, angle)) {
            return;
        }

        const bool torch = kind == Kind::Torch;
        const auto flame = static_cast<int>(m_flames.size());
        m_instances.back().flame = flame;
        const float ground = heightAt(position.x, position.z);
        m_flames.push_back({
            .position = {position.x, ground + (torch ? height * 1.2f : height * 0.9f), position.z},
            .foot = {position.x, ground + (torch ? height * 0.85f : height * 0.08f), position.z},
            .torch = torch,
            .size = torch ? 0.32f : 0.7f,
            .lightRadius = torch ? 3.2f : 6.0f,
            .lightStrength = torch ? 1.0f : 1.6f
        });
    }

    void Terrain::scatter() {
        m_instances.clear();
        m_footprints.clear();
        m_flames.clear();

        surroundWithFence();

        const int w = static_cast<int>(m_width);
        const int h = static_cast<int>(m_height);

        addFlame(Kind::Bonfire, CampfirePosition, 0.27f, 0.6f);
        m_footprints.back().radius += 0.5f;

        constexpr int torchSpacing = 3;
        constexpr float torchHeight = 0.46f;
        constexpr float torchOffset = 0.95f;
        const auto addTorch = [&](const float x, const float z) {
            const float angle = hash01(static_cast<int>(x * 10.0f), static_cast<int>(z * 10.0f), 401) * 2.0f * PI;
            addFlame(Kind::Torch, {x, 0.0f, z}, torchHeight, angle);
        };
        for (int x = 0; x < w; x += torchSpacing) {
            addTorch(static_cast<float>(x), -torchOffset);
            addTorch(static_cast<float>(x), static_cast<float>(h - 1) + torchOffset);
        }
        for (int z = 0; z < h; z += torchSpacing) {
            addTorch(-torchOffset, static_cast<float>(z));
            addTorch(static_cast<float>(w - 1) + torchOffset, static_cast<float>(z));
        }

        layArena();
        surroundPond();
        scatterSolids();
        scatterGround();
    }

    // The medallion and its circle of old stones, then flagstones along the paths. Only decoration.
    void Terrain::layArena() {
        const Vector2 center = arenaCenter();
        const auto &slabs = m_kinds[static_cast<std::size_t>(Kind::Slab)];
        const auto &menhirs = m_kinds[static_cast<std::size_t>(Kind::Menhir)];
        const auto freeOfSpots = [](const Vector2 spot) {
            return std::hypot(spot.x - std::round(spot.x), spot.y - std::round(spot.y)) > 0.36f;
        };

        if (hasFountain()) {
            placeScaled(Kind::Medallion, m_kinds[static_cast<std::size_t>(Kind::Medallion)].front(),
                        {center.x, 0.0f, center.y}, 0.1f, 0.4f);
            m_fountain.place({center.x, heightAt(center.x, center.y), center.y});
        }
        if (hasCircle()) {
            // The stones stand on the borders of the cells, away from the monsters, and leave the paths open.
            for (int i = 0; i < 8; ++i) {
                const float sideX = (i & 1) != 0 ? 1.0f : -1.0f;
                const float sideZ = (i & 2) != 0 ? 1.0f : -1.0f;
                const bool swap = (i & 4) != 0;
                const Vector2 spot{center.x + sideX * (swap ? 1.0f : 1.5f), center.y + sideZ * (swap ? 1.5f : 1.0f)};
                const float roll = hash01(i, 5, 951);
                placeScaled(Kind::Menhir, menhirs[static_cast<std::size_t>(i * 2 + i / 3) % menhirs.size()],
                            {spot.x, 0.0f, spot.y}, 0.085f + 0.03f * roll, hash01(i, 6, 951) * 2.0f * PI);
            }
        }

        for (int side = 0; side < 4; ++side) {
            const float direction = side % 2 == 0 ? 1.0f : -1.0f;
            const float middle = side < 2 ? center.x : center.y;
            const float length = direction > 0.0f ? static_cast<float>(side < 2 ? m_width : m_height) - 0.5f - middle : middle + 0.5f;
            for (int i = 0; ; ++i) {
                const float along = 0.85f + 0.37f * static_cast<float>(i) + 0.08f * hash01(i, side, 961);
                if (along > length - 0.1f) {
                    break;
                }
                if (hash01(i, side, 962) > 0.72f) {
                    continue; // Lost under the earth long ago.
                }
                const float across = pathLine(side, along) + 0.12f * (hash01(i, side, 963) - 0.5f);
                const Vector2 spot = side < 2
                                         ? Vector2{center.x + direction * along, center.y + across}
                                         : Vector2{center.x + across, center.y + direction * along};
                const std::size_t slab = slabs[static_cast<std::size_t>(hash01(i, side, 964) * 3.0f) % slabs.size()];
                if (freeOfSpots(spot)) {
                    placeScaled(Kind::Slab, slab, {spot.x, 0.0f, spot.y}, 0.075f + 0.035f * hash01(i, side, 965),
                                hash01(i, side, 966) * 2.0f * PI);
                }
            }
        }

        // A few lone ones, forgotten in the grass.
        for (int z = 0; z < static_cast<int>(m_height); ++z) {
            for (int x = 0; x < static_cast<int>(m_width); ++x) {
                if (hash01(x, z, 971) > 0.16f) {
                    continue;
                }
                const Vector2 corner = CELL_SPOTS[static_cast<int>(hash01(x, z, 972) * 8.0f) % 8];
                const Vector2 spot{static_cast<float>(x) + corner.x, static_cast<float>(z) + corner.y};
                if (outsideDistance(spot.x, spot.y) == 0.0f && pathAt(spot.x, spot.y) < 0.1f) {
                    placeScaled(Kind::Slab, slabs[static_cast<std::size_t>(hash01(x, z, 973) * 3.0f) % slabs.size()],
                                {spot.x, 0.0f, spot.y}, 0.06f + 0.05f * hash01(x, z, 974), hash01(x, z, 975) * 2.0f * PI);
                }
            }
        }
    }

    // Rocks and bushes on the shore, then nothing else may grow in the water or on the cliff.
    void Terrain::surroundPond() {
        int seed = 0;
        for (const auto &[position, height, angle, bush]: m_pond.surroundings()) {
            place(bush ? Kind::Bush : Kind::Rock, hash01(seed++, 7, 981), position, height, angle);
        }
        for (const auto &[from, to, radius]: m_pond.areas()) {
            m_footprints.push_back({from, to, radius});
        }
        const auto &stream = m_island.stream();
        for (std::size_t i = 10; i < stream.size(); i += 10) {
            m_footprints.push_back({{stream[i - 10].x, stream[i - 10].z}, {stream[i].x, stream[i].z}, 0.42f});
        }
    }

    void Terrain::scatterSolids() {
        const int w = static_cast<int>(m_width);
        const int h = static_cast<int>(m_height);

        for (int z = -MARGIN; z < h + MARGIN; ++z) {
            for (int x = -MARGIN; x < w + MARGIN; ++x) {
                const bool inside = x >= 0 && x < w && z >= 0 && z < h;
                const float fx = static_cast<float>(x);
                const float fz = static_cast<float>(z);
                const float distance = outsideDistance(fx, fz);
                const float angle = hash01(x, z, 3) * 2.0f * PI;

                if (inside) {
                    if (hash01(x, z, 53) < 0.03f + 0.05f * clump(x, z, 0.25f, 120.0f)) {
                        const Vector2 spot = CELL_SPOTS[static_cast<int>(hash01(x, z, 59) * 8.0f) % 8];
                        place(Kind::Rock, hash01(x, z, 61), {fx + spot.x, 0.0f, fz + spot.y},
                              0.04f + 0.04f * hash01(x, z, 71), angle);
                    }
                    continue;
                }

                const Vector3 jitter{
                    fx + (hash01(x, z, 11) - 0.5f) * 0.9f,
                    0.0f,
                    fz + (hash01(x, z, 13) - 0.5f) * 0.9f
                };
                if (outsideDistance(jitter.x, jitter.z) < 0.8f) {
                    continue;
                }

                // Leave the campfire in a clearing; the ground pass fills it with flowers.
                if (inCampClearing(jitter.x, jitter.z)) {
                    continue;
                }
                // The pond must stay in sight: only low plants between the water and the arena.
                const bool view = m_pond.hides({jitter.x, jitter.z});
                const float roll = hash01(x, z, 7);
                if (view && (roll < 0.36f || roll > 0.50f)) {
                    continue;
                }
                if (distance > 1.6f && roll < 0.36f) {
                    const bool pine = hash01(x, z, 37) < 0.35f + 0.3f * smooth(Clamp(distance / 10.0f, 0.0f, 1.0f));
                    Kind canopy = pine ? Kind::Pine : Kind::Tree;
                    if (x < 0 && z >= 0 && z < h) {
                        canopy = Kind::Birch;
                    } else if (x >= w && z >= 0 && z < h) {
                        canopy = Kind::Pine;
                    }
                    place(canopy, hash01(x, z, 29), jitter,
                          1.3f + 1.5f * hash01(x, z, 17), angle);
                } else if (roll < 0.43f) {
                    place(Kind::Rock, hash01(x, z, 61), jitter, 0.2f + 0.6f * hash01(x, z, 71), angle);
                } else if (roll < 0.55f) {
                    place(Kind::Bush, hash01(x, z, 107), jitter, 0.3f + 0.3f * hash01(x, z, 113), angle);
                } else if (roll < 0.58f && distance > 1.6f) {
                    place(Kind::Deco, hash01(x, z, 131), jitter, 0.15f + 0.15f * hash01(x, z, 137), angle);
                }
            }
        }
    }

    void Terrain::scatterGround() {
        const int w = static_cast<int>(m_width);
        const int h = static_cast<int>(m_height);

        for (int z = -MARGIN; z < h + MARGIN; ++z) {
            for (int x = -MARGIN; x < w + MARGIN; ++x) {
                const bool inside = x >= 0 && x < w && z >= 0 && z < h;
                const float fx = static_cast<float>(x);
                const float fz = static_cast<float>(z);
                const bool clearing = !inside && inCampClearing(fx, fz);
                const int attempts = (inside || clearing) ? 4 : 2;
                const float density = inside ? 0.3f : 0.5f;

                for (int k = 0; k < attempts; ++k) {
                    const auto seed = static_cast<unsigned>((inside ? 500 : 700) + k * 10);
                    if (hash01(x, z, seed) > density) {
                        continue;
                    }
                    const Vector3 position{
                        fx + (hash01(x, z, seed + 1) - 0.5f) * 0.95f,
                        0.0f,
                        fz + (hash01(x, z, seed + 2) - 0.5f) * 0.95f
                    };
                    if (inside && (pathAt(position.x, position.z) > 0.1f
                                   || std::hypot(position.x - fx, position.z - fz) < 0.38f)) {
                        continue; // Nothing on the paths nor on the harvest spots.
                    }
                    const float flowerChance = clearing ? 0.85f : (inside ? 0.45f : 0.2f);
                    const bool flower = hash01(x, z, seed + 3) < flowerChance;
                    const float size = inside
                                           ? (flower ? 0.09f + 0.05f * hash01(x, z, seed + 5) : 0.07f + 0.06f * hash01(x, z, seed + 5))
                                           : 0.14f + 0.12f * hash01(x, z, seed + 5);
                    place(flower ? Kind::Flower : Kind::Grass, hash01(x, z, seed + 4), position, size,
                          hash01(x, z, seed + 6) * 2.0f * PI);
                }
            }
        }
    }

    void Terrain::drawInstance(
        const Lighting &lighting,
        const Instance &instance,
        const float time,
        const float distance
    ) const {
        const auto &prop = m_props[instance.prop];
        if (!lighting.sees(prop.bounds, instance.transform)) {
            return;
        }

        if (instance.flame < 0) {
            lighting.drawModel(prop.at(distance), instance.transform, WHITE, prop.emissive);
            return;
        }

        const float seed = static_cast<float>(instance.flame);
        if (prop.animationCount > 0) {
            const ModelAnimation &animation = prop.animations[0];
            const int frame = static_cast<int>((time + seed * 0.37f) * 30.0f) % std::max(animation.frameCount, 1);
            UpdateModelAnimation(prop.model, animation, frame);
        }
        lighting.drawModel(prop.model, instance.transform, WHITE, prop.emissive, 0.7f + 0.6f * flicker(time, seed));
    }

    void Terrain::draw(const Lighting &lighting, const Camera3D &camera, const float time) const {
        m_pond.prepare(lighting, time);
        lighting.setMatte(1.0f);
        for (const Mesh &chunk: m_chunks) {
            lighting.drawMesh(chunk, m_material, MatrixIdentity());
        }
        lighting.setMatte(0.0f);
        m_island.draw(lighting);
        m_grass.draw(lighting, camera, time);
        bool swaying = false;
        for (const auto &instance: m_instances) {
            if (instance.sways != swaying) {
                swaying = instance.sways;
                lighting.setSway(swaying ? 1.0f : 0.0f, time);
            }
            const Vector3 position{instance.transform.m12, instance.transform.m13, instance.transform.m14};
            drawInstance(lighting, instance, time, Vector3Distance(position, camera.position));
        }
        lighting.setSway(0.0f, time);
        m_pond.draw(lighting, camera, time);
        m_island.drawWater(lighting, time);
        m_fountain.draw(lighting, camera, time);
    }

    void Terrain::drawShadowCasters(const Lighting &lighting, const float time) const {
        for (const auto &instance: m_instances) {
            if (instance.castsShadow) {
                // The light models are enough for a shadow.
                drawInstance(lighting, instance, time, std::numeric_limits<float>::max());
            }
        }
        m_pond.drawShadowCasters(lighting, time);
        m_fountain.drawShadowCasters(lighting);
    }

    void Terrain::beginFlames(const float time) const {
        SetShaderValue(m_flameShader, m_flameTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        BeginShaderMode(m_flameShader);
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    }

    void Terrain::endFlames() const {
        EndBlendMode();
        EndShaderMode();
    }

    void Terrain::drawFlames(const Camera3D &camera, const float time) const {
        // Flames stand upright, and lean toward the camera when it looks down on them.
        const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        const Vector3 cameraUp = Vector3CrossProduct(right, forward);
        const Vector3 up = Vector3Normalize(Vector3Lerp({0.0f, 1.0f, 0.0f}, cameraUp, 0.45f));

        beginFlames(time);

        const auto drawFire = [&](const Texture2D &fire, const Vector3 foot, const Vector2 size, const int seed) {
            // Every flame starts elsewhere in the film, one in two is mirrored.
            const bool mirrored = hash01(seed, 0, 823) < 0.5f;
            const float width = static_cast<float>(fire.width);
            const Rectangle source{
                mirrored ? width : 0.0f, 0.0f, mirrored ? -width : width, static_cast<float>(fire.height)
            };
            const Color start{static_cast<unsigned char>(hash01(seed, 1, 823) * 255.0f), 255, 255, 255};
            DrawBillboardPro(camera, fire, source, foot, up, size, {size.x * 0.5f, 0.0f}, 0.0f, start);
        };

        const Vector3 towardCamera = Vector3Normalize({-forward.x, 0.0f, -forward.z});
        for (std::size_t i = 0; i < m_flames.size(); ++i) {
            const auto &flame = m_flames[i];
            const int seed = static_cast<int>(i) * 2;
            if (flame.torch) {
                drawFire(m_torchFire, flame.foot, {0.38f, 0.42f}, seed);
                continue;
            }
            // A tall fire inside the logs, and a small one licking the front of them.
            drawFire(m_campFire, flame.foot, {0.88f, 1.0f}, seed);
            drawFire(m_campFire, Vector3Add(flame.foot, Vector3Scale(towardCamera, 0.13f)), {0.56f, 0.56f}, seed + 1);
        }

        endFlames();
    }

    void Terrain::drawGlow(const Camera3D &camera, const float time, const float night) const {
        if (m_glow.id == 0 || m_flames.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        m_pond.drawMist(camera, time, night);
        m_island.drawMist(camera, time, night);
        m_fountain.drawStreams(camera, time, night);

        const float strength = 0.35f + 0.65f * night;

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        drawFlames(camera, time);
        BeginBlendMode(BLEND_ADDITIVE);

        for (std::size_t i = 0; i < m_flames.size(); ++i) {
            const auto &flame = m_flames[i];
            const float seed = static_cast<float>(i);
            const float pulse = flicker(time, seed);

            // The halo is a flat picture: brought closer to the camera, it no longer cuts the ground in a straight line.
            const Vector3 toCamera = Vector3Subtract(camera.position, flame.position);
            const float distance = std::max(Vector3Length(toCamera), 0.001f);
            const float forward = std::min(flame.size * 1.7f / distance, 0.6f);
            const Vector3 halo = Vector3Add(flame.position, Vector3Scale(toCamera, forward));
            DrawBillboard(camera, m_glow, halo, flame.size * (3.0f + 0.4f * pulse) * (1.0f - forward),
                          Fade(Color{255, 120, 40, 255}, 0.35f * strength * pulse));

            for (int k = 0; k < 6; ++k) {
                const float offset = hash01(static_cast<int>(i), k, 811);
                const float life = std::fmod(time * (0.45f + 0.3f * offset) + offset, 1.0f);
                const float sway = std::sin(time * 3.0f + offset * 20.0f) * 0.12f * flame.size;
                const Vector3 ember{
                    flame.position.x + sway + (offset - 0.5f) * 0.3f * flame.size,
                    flame.position.y + life * flame.size * 1.8f,
                    flame.position.z + std::cos(time * 2.3f + offset * 13.0f) * 0.12f * flame.size
                };
                DrawBillboard(camera, m_glow, ember, flame.size * 0.05f,
                              Fade(Color{255, 170, 70, 255}, (1.0f - life) * (0.5f + 0.5f * strength)));
            }
        }

        EndBlendMode();
        rlEnableDepthMask();
    }

    void Terrain::collectLights(std::vector<PointLight> &lights, const float time, const float night) const {
        const float base = 0.4f + 2.2f * night;
        for (std::size_t i = 0; i < m_flames.size(); ++i) {
            const auto &flame = m_flames[i];
            const float intensity = base * flame.lightStrength * flicker(time, static_cast<float>(i));
            lights.push_back({
                .position = flame.position,
                .color = Vector3Scale({1.0f, 0.48f, 0.16f}, intensity),
                .radius = flame.lightRadius
            });
        }
        m_fountain.collectLights(lights, time, night);
    }

    std::vector<audio::SoundSource> Terrain::soundSources() const {
        using Kind = audio::SoundSource::Kind;
        std::vector<audio::SoundSource> sources;
        if (m_chunks.empty()) {
            return sources;
        }
        const Vector2 fall = m_pond.center(), middle = arenaCenter();
        sources.push_back({Kind::Cascade, {fall.x, 0.6f, fall.y}});
        if (hasFountain()) {
            sources.push_back({Kind::Fountain, {middle.x, 0.5f, middle.y}});
        }
        // Four places along the brook are enough to hear all of it.
        const auto &stream = m_island.stream();
        for (std::size_t i = 1; i <= 4 && !stream.empty(); ++i) {
            sources.push_back({Kind::Brook, stream[(stream.size() - 1) * i / 4]});
        }
        for (const Flame &flame: m_flames) {
            sources.push_back({flame.torch ? Kind::Torch : Kind::Campfire, flame.position});
        }
        return sources;
    }

    void Terrain::clearChunks() {
        for (const Mesh &chunk: m_chunks) {
            UnloadMesh(chunk);
        }
        m_chunks.clear();
        m_grass.clear();
        m_pond.clear();
        m_island.clear();
        m_fountain.remove();
        m_instances.clear();
        m_footprints.clear();
        m_flames.clear();
        m_width = m_height = 0;
        if (m_material.maps != nullptr) {
            MemFree(m_material.maps);
            m_material = {};
        }
    }

    std::vector<Vector3> Terrain::bushes() const {
        std::vector<Vector3> tops;
        for (const Instance &instance: m_instances) {
            const Matrix &place = instance.transform;
            if (std::ranges::contains(m_kinds[static_cast<std::size_t>(Kind::Bush)], instance.prop)
                && m_island.inside(place.m12, place.m14) > 0.0f) {
                const BoundingBox &bounds = m_props[instance.prop].bounds;
                const Vector3 middle = Vector3Lerp(bounds.min, bounds.max, 0.5f);
                tops.push_back(Vector3Transform({middle.x, bounds.max.y, middle.z}, place));
            }
        }
        return tops;
    }

    const LoadedModel &Terrain::rock(const int seed) const {
        const auto &rocks = m_kinds[static_cast<std::size_t>(Kind::Rock)];
        return m_props[rocks[static_cast<std::size_t>(seed) % rocks.size()]];
    }

    void Terrain::unload() {
        clearChunks();
        m_grass.unload();
        m_pond.unload();
        m_island.unload();
        m_fountain.unload();
        for (auto &prop: m_props) {
            unloadModel(prop);
        }
        m_props.clear();
        for (auto &kind: m_kinds) {
            kind.clear();
        }
        if (m_glow.id != 0) {
            UnloadTexture(m_glow);
            UnloadTexture(m_torchFire);
            UnloadTexture(m_campFire);
            UnloadShader(m_flameShader);
            m_glow = m_torchFire = m_campFire = {};
            m_flameShader = {};
        }
    }
}
