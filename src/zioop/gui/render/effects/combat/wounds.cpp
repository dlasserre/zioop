#include "zioop/gui/render/effects/combat/wounds.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/flame.hpp"
#include "zioop/gui/render/effects/steam.hpp"

import std;

namespace gui::render {
    namespace {
        std::optional<Vector3> sore(const Impact &impact, const int k) {
            if (impact.points.empty()) {
                return {};
            }
            for (int attempt = 0; attempt < 6; ++attempt) {
                const float chance = impact.chance(k * 7 + attempt, 1319) * 0.999f;
                const Vector3 point = impact.points[static_cast<std::size_t>(chance * static_cast<float>(impact.points.size()))];
                const float up = (point.y - impact.feet.y) / impact.height;
                if (up > 0.30f && up < 0.80f) {
                    return point;
                }
            }
            return {};
        }
    }

    void DrawLickingFlames(const FrameView &view, const Impact &impact) {
        for (int k = 0; k < 3 + static_cast<int>(impact.level); ++k) {
            const float strength = Wave(impact.age, 0.02f, 0.18f, 0.5f + 0.4f * impact.chance(k, 1321), 1.0f + 0.5f * impact.chance(k, 1327));
            const auto point = strength > 0.0f ? sore(impact, k) : std::nullopt;
            if (point) {
                const float length = impact.height * (0.22f + 0.05f * impact.level) * (0.45f + 0.55f * strength);
                DrawFlame(view, view.terrain.flames().torchFire(), Vector3Subtract(*point, {0.0f, length * 0.2f, 0.0f}), {0.0f, length, 0.0f},
                          length * 0.75f, impact.seed + k, strength);
            }
        }
    }

    void DrawLeftArcs(const Lightning &lightning, const Impact &impact) {
        const float strength = Wave(impact.age, 0.0f, 0.05f, 0.45f, 1.15f);
        const int beat = static_cast<int>(impact.age * 13.0f);
        for (int k = 0; strength > 0.0f && k < 2 + static_cast<int>(impact.level); ++k) {
            const auto from = sore(impact, k + beat * 17), to = sore(impact, k + beat * 17 + 90);
            if (from && to && impact.chance(k + beat, 1361) < 0.5f + 0.5f * strength) {
                lightning.arc(*from, *to, impact.height * 0.035f, 0.55f, impact.seed + 37 * k, strength);
            }
        }
    }

    void DrawDentSteam(const FrameView &view, const Impact &impact, const float night) {
        for (int k = 0; k < 9; ++k) {
            const float life = (impact.age - 0.12f - 0.09f * static_cast<float>(k)) / 0.7f;
            if (life > 0.0f && life < 1.0f) {
                const Vector3 place = Vector3Add(impact.heart, {0.05f * std::sin(static_cast<float>(k) * 2.1f + life * 3.0f),
                                                                impact.height * 0.8f * life, 0.05f * life});
                DrawSteam(view, place, impact.height * (0.10f + 0.28f * life), 0.38f * std::min(life * 6.0f, 1.0f) * (1.0f - life), night);
            }
        }
    }
}
