#include "zioop/gui/world/pond/pond_fish.hpp"

#include <raymath.h>

import std;

namespace gui::world {
    namespace {
        struct Loop {
            Vector2 center, half, uneven;
            float depth, speed;
        };
        constexpr std::array<Loop, 3> Loops{{
            {{-0.16f, 2.10f}, {2.03f, 0.97f}, {-0.16f, 0.11f}, 0.12f, 0.15f},
            {{-0.95f, 2.55f}, {0.69f, 0.51f}, {-0.01f, 0.01f}, 0.23f, -0.36f},
            {{1.24f, 2.10f}, {0.72f, 0.84f}, {-0.11f, 0.03f}, 0.23f, -0.31f}
        }};
    }

    std::array<PondFish, 6> fishAt(const PondBasin &basin, const float time) {
        std::array<PondFish, 6> fish{};
        for (std::size_t i = 0; i < fish.size(); ++i) {
            const float n = static_cast<float>(i);
            const Loop &loop = Loops[i / 2];
            const auto along = [&](const float t) {
                const float a = loop.speed * t + 0.2f * std::sin(t * 0.23f) + PI * static_cast<float>(i % 2);
                return basin.toWorld(loop.center.x + loop.half.x * std::cos(a) + loop.uneven.x * std::sin(a * 2.0f),
                               loop.center.y + loop.half.y * std::sin(a) + loop.uneven.y * std::sin(a * 3.0f));
            };
            constexpr float step = 0.05f;
            const Vector2 before = along(time - step), here = along(time), next = along(time + step);
            const Vector2 from = Vector2Subtract(here, before), to = Vector2Subtract(next, here);
            const float height = basin.level() - loop.depth + 0.015f * std::sin(time * 0.6f + n);
            const float scale = 0.075f + 0.01f * static_cast<float>(i % 3);
            fish[i].body = {variantOf(PondItem::KoiA, static_cast<int>(i % 4)),
                            {here.x, height, here.y}, scale, std::atan2(to.x, to.y), 0.0f};

            const float turn = std::atan2(to.x * from.y - to.y * from.x, Vector2DotProduct(from, to));
            const float bend = 0.5f * scale * turn / std::max(Vector2Length(to), 0.0001f);
            fish[i].stroke = {time * (5.0f + 0.4f * n) + n * 2.0f, 0.024f + 0.012f * std::sin(time * 0.7f + n * 1.7f), bend};
        }
        return fish;
    }
}
