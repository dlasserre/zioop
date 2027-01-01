#include "zioop/gui/render/effects/forge/golem_steam.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/steam.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    void DrawGolemSteam(const FrameView &view, const Golem &golem, const float night) {
        const auto &furnace = golem.furnace;
        const Vector3 drift = Vector3Scale(golem.forward, -0.9f * golem.walk);
        for (std::size_t side = 0; side < golem.steam.size(); ++side) {
            const Vector3 from = golem.steam[side];
            const int seed = golem.seed + 37 * static_cast<int>(side);
            for (int k = 0; k < furnace.puffs; ++k) {
                const float clock = view.elapsed * 0.55f + static_cast<float>(k) / static_cast<float>(furnace.puffs) +
                                    0.5f * static_cast<float>(side);
                const float life = clock - std::floor(clock);
                const int turn = seed + k + static_cast<int>(clock) * 53;
                const auto jitter = [&](const int number) { return world::hash01(turn, number, 1087) - 0.5f; };
                Vector3 cloud = Vector3Add(from, Vector3Scale(drift, golem.height * life));
                cloud.x += golem.height * 0.30f * jitter(0) * life;
                cloud.y += golem.height * 0.75f * life * (1.4f - 0.4f * life);
                cloud.z += golem.height * 0.30f * jitter(1) * life;
                const float size = golem.height * furnace.puff * (1.0f + 2.2f * life) * (0.85f + 0.5f * jitter(2));
                DrawSteam(view, cloud, size, golem.strength * 0.45f * std::min(life * 8.0f, 1.0f) * (1.0f - life), night);
            }
            for (int k = 0; golem.time >= 0.0f && k < 6 + 2 * furnace.puffs; ++k) {
                const float life = (golem.time - Golem::STRIKE_START + 0.05f - 0.014f * static_cast<float>(k)) / 0.40f;
                if (life <= 0.0f || life >= 1.0f) {
                    continue;
                }
                const auto jitter = [&](const int number) { return world::hash01(seed + k, number, 1091) - 0.5f; };
                const float way = golem.height * 1.1f * (1.0f - (1.0f - life) * (1.0f - life));
                const Vector3 cloud{from.x + way * 0.5f * jitter(0), from.y + way * (0.8f + 0.4f * jitter(1)),
                                    from.z + way * 0.5f * jitter(2)};
                DrawSteam(view, cloud, golem.height * furnace.puff * (0.8f + 2.6f * life), 0.60f * (1.0f - life), night);
            }
        }
    }

    void DrawGolemShock(const FrameView &view, const Golem &golem, const float night) {
        const float life = (golem.time - Golem::STRIKE_START) / 0.45f;
        if (life <= 0.0f || life >= 1.0f) {
            return;
        }
        const float open = 1.0f - (1.0f - life) * (1.0f - life);
        const int clouds = 8 + golem.furnace.sparks / 5;
        for (int k = 0; k < clouds; ++k) {
            const float angle = (static_cast<float>(k) + world::hash01(golem.seed, k, 1093)) * 2.0f * PI / static_cast<float>(clouds);
            const float far = golem.furnace.blow * (0.4f + 1.3f * open);
            Vector3 cloud{golem.target.x + std::cos(angle) * far, 0.0f, golem.target.z + std::sin(angle) * far};
            cloud.y = view.terrain.heightAt(cloud.x, cloud.z) + golem.furnace.blow * (0.15f + 0.35f * life);
            DrawSteam(view, cloud, golem.furnace.blow * (0.5f + 0.9f * open), 0.42f * (1.0f - life), night);
        }
    }
}
