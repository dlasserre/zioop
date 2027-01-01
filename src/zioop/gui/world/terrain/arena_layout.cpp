#include "zioop/gui/world/terrain/arena_layout.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        using Kind = Scenery::Kind;

        bool freeOfSpots(const Vector2 spot) {
            return std::hypot(spot.x - std::round(spot.x), spot.y - std::round(spot.y)) > 0.36f;
        }

        void raiseCircle(const Ground &ground, Scenery &scenery) {
            const Vector2 center = ground.arenaCenter();
            const auto &menhirs = scenery.variants(Kind::Menhir);
            for (int i = 0; i < 8; ++i) {
                const float sideX = (i & 1) != 0 ? 1.0f : -1.0f;
                const float sideZ = (i & 2) != 0 ? 1.0f : -1.0f;
                const bool swap = (i & 4) != 0;
                const Vector2 spot{center.x + sideX * (swap ? 1.0f : 1.5f), center.y + sideZ * (swap ? 1.5f : 1.0f)};
                const float roll = hash01(i, 5, 951);
                scenery.placeScaled(Kind::Menhir, menhirs[static_cast<std::size_t>(i * 2 + i / 3) % menhirs.size()],
                            {spot.x, 0.0f, spot.y}, 0.085f + 0.03f * roll, hash01(i, 6, 951) * 2.0f * PI);
            }
        }

        void pavePaths(const Ground &ground, Scenery &scenery) {
            const Vector2 center = ground.arenaCenter();
            for (int side = 0; side < 4; ++side) {
                const float direction = side % 2 == 0 ? 1.0f : -1.0f;
                const float middle = side < 2 ? center.x : center.y;
                const float length = direction > 0.0f ? static_cast<float>(side < 2 ? ground.width() : ground.height()) - 0.5f - middle : middle + 0.5f;
                for (int i = 0; ; ++i) {
                    const float along = 0.85f + 0.37f * static_cast<float>(i) + 0.08f * hash01(i, side, 961);
                    if (along > length - 0.1f) {
                        break;
                    }
                    if (hash01(i, side, 962) > 0.72f) {
                        continue;
                    }
                    const float across = Ground::pathLine(side, along) + 0.12f * (hash01(i, side, 963) - 0.5f);
                    const Vector2 spot = side < 2
                                             ? Vector2{center.x + direction * along, center.y + across}
                                             : Vector2{center.x + across, center.y + direction * along};
                    const std::size_t slab = scenery.variant(Kind::Slab, hash01(i, side, 964));
                    if (freeOfSpots(spot)) {
                        scenery.placeScaled(Kind::Slab, slab, {spot.x, 0.0f, spot.y}, 0.075f + 0.035f * hash01(i, side, 965),
                                    hash01(i, side, 966) * 2.0f * PI);
                    }
                }
            }
        }

        void dropLooseSlabs(const Ground &ground, Scenery &scenery) {
            for (int z = 0; z < static_cast<int>(ground.height()); ++z) {
                for (int x = 0; x < static_cast<int>(ground.width()); ++x) {
                    if (hash01(x, z, 971) > 0.16f) {
                        continue;
                    }
                    const Vector2 corner = Ground::cellSpot(hash01(x, z, 972));
                    const Vector2 spot{static_cast<float>(x) + corner.x, static_cast<float>(z) + corner.y};
                    if (ground.outsideDistance(spot.x, spot.y) == 0.0f && ground.pathAt(spot.x, spot.y) < 0.1f) {
                        scenery.placeScaled(Kind::Slab, scenery.variant(Kind::Slab, hash01(x, z, 973)),
                                    {spot.x, 0.0f, spot.y}, 0.06f + 0.05f * hash01(x, z, 974), hash01(x, z, 975) * 2.0f * PI);
                    }
                }
            }
        }
    }

    void surroundWithFence(const Ground &ground, Scenery &scenery) {
        if (scenery.variants(Kind::Fence).empty()) {
            return;
        }

        constexpr float gap = 0.2f;
        constexpr float targetLength = 0.5f;
        constexpr float modelLength = 2.43f;

        const float minX = -0.5f - gap;
        const float minZ = -0.5f - gap;
        const float maxX = static_cast<float>(ground.width()) - 0.5f + gap;
        const float maxZ = static_cast<float>(ground.height()) - 0.5f + gap;

        const auto side = [&](const Vector3 from, const Vector3 to, const float angle) {
            const float length = Vector3Distance(from, to);
            const int count = std::max(1, static_cast<int>(std::ceil(length / targetLength)));
            const float segment = length / static_cast<float>(count);
            const float scale = segment / modelLength;
            const Vector3 direction = Vector3Normalize(Vector3Subtract(to, from));

            for (int i = 0; i < count; ++i) {
                const Vector3 post = Vector3Add(from, Vector3Scale(direction, static_cast<float>(i) * segment));
                const float roll = hash01(static_cast<int>(post.x * 10.0f), static_cast<int>(post.z * 10.0f), 409);
                scenery.placeScaled(Kind::Fence, scenery.variant(Kind::Fence, roll), post, scale, angle);
            }
            scenery.block({{from.x, from.z}, {to.x, to.z}, 0.06f});
        };

        side({minX, 0.0f, minZ}, {maxX, 0.0f, minZ}, 0.0f);
        side({maxX, 0.0f, maxZ}, {minX, 0.0f, maxZ}, PI);
        side({minX, 0.0f, maxZ}, {minX, 0.0f, minZ}, PI / 2.0f);
        side({maxX, 0.0f, minZ}, {maxX, 0.0f, maxZ}, -PI / 2.0f);
    }

    void lightArena(const Ground &ground, Scenery &scenery, Flames &flames) {
        const int w = static_cast<int>(ground.width());
        const int h = static_cast<int>(ground.height());

        flames.light(ground, scenery, Kind::Bonfire, Ground::CampfirePosition, 0.27f, 0.6f);
        scenery.widenLastFootprint(0.5f);

        constexpr int torchSpacing = 3;
        constexpr float torchHeight = 0.46f;
        constexpr float torchOffset = 0.95f;
        const auto addTorch = [&](const float x, const float z) {
            const float angle = hash01(static_cast<int>(x * 10.0f), static_cast<int>(z * 10.0f), 401) * 2.0f * PI;
            flames.light(ground, scenery, Kind::Torch, {x, 0.0f, z}, torchHeight, angle);
        };
        for (int x = 0; x < w; x += torchSpacing) {
            addTorch(static_cast<float>(x), -torchOffset);
            addTorch(static_cast<float>(x), static_cast<float>(h - 1) + torchOffset);
        }
        for (int z = 0; z < h; z += torchSpacing) {
            addTorch(-torchOffset, static_cast<float>(z));
            addTorch(static_cast<float>(w - 1) + torchOffset, static_cast<float>(z));
        }
    }

    void layArena(const Ground &ground, Scenery &scenery, Fountain &fountain) {
        if (ground.hasFountain()) {
            const Vector2 center = ground.arenaCenter();
            scenery.placeScaled(Kind::Medallion, scenery.variants(Kind::Medallion).front(),
                                {center.x, 0.0f, center.y}, 0.1f, 0.4f);
            fountain.place({center.x, ground.heightAt(center.x, center.y), center.y});
        }
        if (ground.hasCircle()) {
            raiseCircle(ground, scenery);
        }
        pavePaths(ground, scenery);
        dropLooseSlabs(ground, scenery);
    }
}
