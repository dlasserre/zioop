#include "zioop/gui/world/terrain/islets.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"
#include "zioop/gui/world/terrain/ground_mesh.hpp"

import std;

namespace gui::world {
    namespace {
        using Kind = Scenery::Kind;

        void plantIslet(const Islet &islet, Scenery &scenery) {
            const int s = static_cast<int>(islet.seed);
            const auto on = [&](const int i, const float reach) {
                const float angle = (static_cast<float>(i) * 0.38f + hash01(s, i, 1001)) * 2.0f * PI;
                const float r = islet.edgeAt(angle) * reach;
                const float x = std::cos(angle) * r, z = std::sin(angle) * r;
                return Vector3{islet.position.x + x, islet.topAt(x, z) - 0.03f, islet.position.z + z};
            };
            const int trees = islet.radius > 2.1f ? 3 : 1;
            for (int i = 0; i < trees; ++i) {
                scenery.placeAloft(hash01(s, i, 1003) < 0.55f ? Kind::Pine : Kind::Tree, hash01(s, i, 1005), on(i, i == 0 ? 0.12f : 0.55f),
                    (i == 0 ? 2.1f : 1.4f) + 0.6f * hash01(s, i, 1007), MatrixRotateY(hash01(s, i, 1009) * 6.0f));
            }
            for (int i = 0; i < 6; ++i) {
                scenery.placeAloft(i % 2 == 0 ? Kind::Rock : Kind::Bush, hash01(s, i, 1011), on(i + 7, 0.35f + 0.45f * hash01(s, i, 1013)),
                    0.2f + 0.35f * hash01(s, i, 1015), MatrixRotateY(hash01(s, i, 1017) * 6.0f));
            }
        }

        void sowIslet(const Islet &islet, Grass &grass) {
            const int s = static_cast<int>(islet.seed);
            std::vector<Blade> blades;
            for (int i = 0; i < static_cast<int>(3000.0f * islet.radius * islet.radius); ++i) {
                const float angle = hash01(i, s, 1019) * 2.0f * PI;
                const float r = islet.edgeAt(angle) * std::sqrt(hash01(i, s, 1021)) * 0.99f;
                const float x = std::cos(angle) * r, z = std::sin(angle) * r;
                const float light = 0.75f + 0.4f * hash01(i, s, 1023);
                Blade blade{
                    .root = {islet.position.x + x, islet.topAt(x, z) - 0.006f, islet.position.z + z},
                    .height = Grass::Height * (0.4f + 0.8f * hash01(i, s, 1025)),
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
            grass.plant(blades, islet.position, islet.radius * 1.5f);
        }
    }

    std::vector<Mesh> dressIslets(const Ground &ground, Scenery &scenery, Grass &grass) {
        std::vector<Mesh> meshes;
        for (const auto &islet: ground.island().islets()) {
            meshes.push_back(buildIsletMesh(islet));
            plantIslet(islet, scenery);
            sowIslet(islet, grass);
        }
        return meshes;
    }

    void floatRocks(const Ground &ground, Scenery &scenery) {
        const Vector2 center = ground.arenaCenter();
        const Vector3 fall = ground.island().brook().points().back();
        for (int i = 0; i < 70; ++i) {
            const float angle = (static_cast<float>(i) + hash01(i, 1, 1041)) / 70.0f * 2.0f * PI;
            const float down = hash01(i, 2, 1041);
            const float far = ground.island().outline().reach(angle) + 2.5f + 6.0f * hash01(i, 3, 1041) - 9.0f * down * down;
            const Vector2 spot{center.x + std::cos(angle) * far, center.y + std::sin(angle) * far};
            if (Vector2Distance(spot, {fall.x, fall.z}) < 7.0f) {
                continue;
            }
            const float size = hash01(i, 4, 1041);
            const Matrix rotation = MatrixRotateXYZ({(hash01(i, 5, 1041) - 0.5f) * 0.9f, hash01(i, 6, 1041) * 6.0f, (hash01(i, 7, 1041) - 0.5f) * 0.9f});
            scenery.placeAloft(Kind::Rock, hash01(i, 8, 1041), {spot.x, 0.6f - 13.0f * down, spot.y},
                0.12f + 1.1f * size * size * size, rotation);
        }
    }
}
