#include "zioop/gui/render/effects/life/lantern_passage.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"

import std;

namespace gui::render {
    void drawSkyLanterns(const FrameView &view, const Passage &passage, const float night, const bool light) {
        const float height = passage.height;
        const auto level = static_cast<float>(passage.level);
        for (int k = 0; k < 12 + 13 * passage.level; ++k) {
            const Particle lamp = passage.birth ? fromBody(passage, k, 0.0f, 0.70f, 0.70f) : fromBody(passage, k, 0.05f, 0.90f, 1.05f);
            if (!lamp.alive()) {
                continue;
            }
            const float away = passage.birth ? 1.0f - lamp.life : lamp.life;
            const float swing = lamp.turn + (passage.birth ? 4.5f : 1.8f) * away;
            const float radius = (passage.birth ? 0.22f + 0.07f * level : 0.12f + 0.07f * level) * std::pow(away, 0.7f);
            const float up = (0.55f + 0.28f * level) * (0.45f + 0.75f * lamp.random) * std::pow(away, 1.5f);
            const Vector3 foot = Vector3Add(lamp.origin, around(swing, radius, up));
            const float size = height * (0.050f + 0.045f * lamp.random) * (0.55f + 0.45f * std::sin(PI * std::min(away * 1.4f, 0.5f)));
            const float shine = passage.birth ? std::min(lamp.life * 5.0f, 1.0f) * (1.0f - 0.5f * lamp.life)
                                              : std::min(lamp.life * 7.0f, 1.0f) * (1.0f - lamp.life * lamp.life);
            const Color color = k % 4 == 3 ? LanternPink : LanternGold;
            const std::array points{foot, Vector3Add(foot, {0.0f, size * 0.7f, 0.0f}), Vector3Add(foot, {0.0f, size * 1.5f, 0.0f}),
                                    Vector3Add(foot, {0.0f, size * 1.9f, 0.0f})};
            std::array widths{size * 0.8f, size * 1.5f, size * 1.7f, size * 0.7f};
            if (!light) {
                drawBand(view, points, widths, Fade(Color{225, 60, 70, 255}, 0.75f * shine));
                continue;
            }
            drawGlow(view, points[1], size * 5.0f, color, (0.30f + 0.25f * night) * shine);
            drawBand(view, points, widths, Fade(color, shine));
            drawGlow(view, Vector3Add(foot, {0.0f, size * 0.5f, 0.0f}), size * 1.1f, Color{255, 245, 215, 255}, shine);
        }
        if (!light) {
            return;
        }
        const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.6f, 0.0f});
        const float work = passage.birth ? wave(passage.age, 0.1f, 0.7f, 1.0f, 1.6f) : wave(passage.age, 0.0f, 0.25f, 0.8f, 1.6f);
        drawGlow(view, heart, height * 2.2f, LanternPink, (0.14f + 0.20f * night) * work);
        const float flash = passage.birth ? wave(passage.age, 0.75f, 0.95f, 1.0f, 1.50f) : wave(passage.age, 0.0f, 0.08f, 0.12f, 0.6f);
        drawGlow(view, heart, height * 1.5f, LanternGold, 0.7f * flash);
    }
}
