#include "zioop/gui/world/terrain/wild_layout.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        using Kind = Scenery::Kind;
    }

    void surroundPond(const Ground &ground, Scenery &scenery) {
        int seed = 0;
        for (const auto &[position, height, angle, bush]: ground.pond().surroundings()) {
            scenery.place(bush ? Kind::Bush : Kind::Rock, hash01(seed++, 7, 981), position, height, angle);
        }
        for (const auto &[from, to, radius]: ground.pond().basin().areas()) {
            scenery.block({from, to, radius});
        }
        const auto &stream = ground.island().brook().points();
        for (std::size_t i = 10; i < stream.size(); i += 10) {
            scenery.block({{stream[i - 10].x, stream[i - 10].z}, {stream[i].x, stream[i].z}, 0.42f});
        }
    }

    void scatterSolids(const Ground &ground, Scenery &scenery) {
        const int w = static_cast<int>(ground.width());
        const int h = static_cast<int>(ground.height());

        for (int z = -Ground::MARGIN; z < h + Ground::MARGIN; ++z) {
            for (int x = -Ground::MARGIN; x < w + Ground::MARGIN; ++x) {
                const bool inside = x >= 0 && x < w && z >= 0 && z < h;
                const float fx = static_cast<float>(x);
                const float fz = static_cast<float>(z);
                const float distance = ground.outsideDistance(fx, fz);
                const float angle = hash01(x, z, 3) * 2.0f * PI;

                if (inside) {
                    if (hash01(x, z, 53) < 0.03f + 0.05f * clump(x, z, 0.25f, 120.0f)) {
                        const Vector2 spot = Ground::cellSpot(hash01(x, z, 59));
                        scenery.place(Kind::Rock, hash01(x, z, 61), {fx + spot.x, 0.0f, fz + spot.y},
                              0.04f + 0.04f * hash01(x, z, 71), angle);
                    }
                    continue;
                }

                const Vector3 jitter{
                    fx + (hash01(x, z, 11) - 0.5f) * 0.9f,
                    0.0f,
                    fz + (hash01(x, z, 13) - 0.5f) * 0.9f
                };
                if (ground.outsideDistance(jitter.x, jitter.z) < 0.8f) {
                    continue;
                }

                if (Ground::inCampClearing(jitter.x, jitter.z)) {
                    continue;
                }
                const bool view = ground.pond().basin().hides({jitter.x, jitter.z});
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
                    scenery.place(canopy, hash01(x, z, 29), jitter,
                          1.3f + 1.5f * hash01(x, z, 17), angle);
                } else if (roll < 0.43f) {
                    scenery.place(Kind::Rock, hash01(x, z, 61), jitter, 0.2f + 0.6f * hash01(x, z, 71), angle);
                } else if (roll < 0.55f) {
                    scenery.place(Kind::Bush, hash01(x, z, 107), jitter, 0.3f + 0.3f * hash01(x, z, 113), angle);
                } else if (roll < 0.58f && distance > 1.6f) {
                    scenery.place(Kind::Deco, hash01(x, z, 131), jitter, 0.15f + 0.15f * hash01(x, z, 137), angle);
                }
            }
        }
    }

    void scatterPlants(const Ground &ground, Scenery &scenery) {
        const int w = static_cast<int>(ground.width());
        const int h = static_cast<int>(ground.height());

        for (int z = -Ground::MARGIN; z < h + Ground::MARGIN; ++z) {
            for (int x = -Ground::MARGIN; x < w + Ground::MARGIN; ++x) {
                const bool inside = x >= 0 && x < w && z >= 0 && z < h;
                const float fx = static_cast<float>(x);
                const float fz = static_cast<float>(z);
                const bool clearing = !inside && Ground::inCampClearing(fx, fz);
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
                    if (inside && (ground.pathAt(position.x, position.z) > 0.1f
                                   || std::hypot(position.x - fx, position.z - fz) < 0.38f)) {
                        continue;
                    }
                    const float flowerChance = clearing ? 0.85f : (inside ? 0.45f : 0.2f);
                    const bool flower = hash01(x, z, seed + 3) < flowerChance;
                    const float size = inside
                                           ? (flower ? 0.09f + 0.05f * hash01(x, z, seed + 5) : 0.07f + 0.06f * hash01(x, z, seed + 5))
                                           : 0.14f + 0.12f * hash01(x, z, seed + 5);
                    scenery.place(flower ? Kind::Flower : Kind::Grass, hash01(x, z, seed + 4), position, size,
                          hash01(x, z, seed + 6) * 2.0f * PI);
                }
            }
        }
    }
}
