#include "zioop/gui/world/pond/pond_mist.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"
#include "zioop/gui/world/pond/pond_impacts.hpp"
#include "zioop/gui/world/water_effects.hpp"

import std;

namespace gui::world {
    void drawPondMist(const PondBasin &basin, const Camera3D &camera, const Texture2D puff, const float time, const float night) {
        const auto tint = [&](const float alpha) { return mistColor(night, alpha); };
        BeginBlendMode(BLEND_ALPHA);
        int seed = 0;
        for (const Vector3 &impact: POND_IMPACTS) {
            const float reach = 0.45f + 0.55f * impact.z;
            for (int i = 0; i < static_cast<int>(20.0f * reach); ++i, ++seed) {
                const float life = std::fmod(time * (0.20f + 0.14f * hash01(seed, 1, 71)) + hash01(seed, 2, 71), 1.0f);
                const Vector2 p = basin.toWorld(impact.x + (hash01(seed, 3, 71) - 0.5f) * 0.75f * reach, impact.y + 0.05f + (0.10f + 0.55f * life) * hash01(seed, 4, 71));
                const Vector3 at{p.x, basin.level() + 0.06f + 0.50f * reach * life, p.y};
                const Vector3 toward = Vector3Normalize(Vector3Subtract(camera.position, at));
                DrawBillboard(camera, puff, Vector3Add(at, Vector3Scale(toward, 0.18f)), (0.28f + 0.62f * life) * reach, tint(0.22f * std::sin(PI * life)));
            }
            for (int i = 0; i < static_cast<int>(70.0f * reach); ++i, ++seed) {
                const float clock = time * (1.3f + 0.7f * hash01(seed, 1, 73)) + hash01(seed, 2, 73);
                const float life = clock - std::floor(clock);
                const int turn = static_cast<int>(clock);
                const float angle = hash01(seed, turn, 79) * 2.0f * PI, speed = (0.10f + 0.36f * hash01(seed, turn, 83)) * reach;
                const float rise = (0.14f + 0.30f * hash01(seed, turn, 89)) * reach;
                const Vector2 p = basin.toWorld(impact.x + (hash01(seed, turn, 97) - 0.5f) * 0.32f * reach + std::cos(angle) * speed * life, impact.y + std::sin(angle) * speed * life);
                const Vector3 at{p.x, basin.level() + rise * 4.0f * life * (1.0f - life), p.y};
                DrawBillboard(camera, puff, at, 0.022f + 0.022f * hash01(seed, turn, 101), tint(0.85f * (1.0f - life * life)));
            }
        }
        EndBlendMode();
    }
}
