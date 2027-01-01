#include "zioop/gui/render/effects/life/light_passage.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"

import std;

namespace gui::render {
    namespace {
        void drawBeam(const FrameView &view, const Vector3 foot, const float height, const float width, const Color color,
                      const float strength) {
            const Vector3 toEye = Vector3Subtract(view.camera.position, foot);
            const Vector3 side = Vector3Scale(Vector3Normalize({toEye.z, 0.0f, -toEye.x}), width * 0.5f);
            const Vector3 top = Vector3Add(foot, {0.0f, height, 0.0f});
            const Color bright = Fade(color, std::clamp(strength, 0.0f, 1.0f));
            const auto corner = [](const Vector3 point, const float v, const Color shade) {
                rlColor4ub(shade.r, shade.g, shade.b, shade.a);
                rlTexCoord2f(0.5f, v);
                rlVertex3f(point.x, point.y, point.z);
            };
            rlSetTexture(view.assets.glow().id);
            rlBegin(RL_QUADS);
            corner(Vector3Subtract(foot, side), 0.0f, bright);
            corner(Vector3Add(foot, side), 1.0f, bright);
            corner(Vector3Add(top, side), 1.0f, Fade(color, 0.0f));
            corner(Vector3Subtract(top, side), 0.0f, Fade(color, 0.0f));
            rlEnd();
            rlSetTexture(0);
        }
    }

    void DrawLightBeam(const FrameView &view, const Passage &passage, const float night) {
        const float beam = passage.birth ? Wave(passage.age, 0.0f, 0.35f, 0.8f, 1.5f)
                                         : Wave(passage.age, 0.0f, 0.4f, 1.0f, 1.8f);
        const float shine = 0.45f + 0.25f * night;
        const float tall = 0.9f + 0.35f * static_cast<float>(passage.level);
        drawBeam(view, passage.feet, tall, 0.42f * (0.4f + 0.6f * beam), passage.color, shine * beam);
        drawBeam(view, passage.feet, tall * 0.8f, 0.14f, ColorBrightness(passage.color, 0.6f), 1.2f * shine * beam);
        DrawGlow(view, Vector3Add(passage.feet, {0.0f, 0.05f, 0.0f}), 0.7f, passage.color, shine * beam);
        for (int k = 0; k < 10 + 8 * passage.level; ++k) {
            const Particle mote = FromBody(passage, k, 0.0f, 1.0f, 0.75f);
            if (mote.alive()) {
                const Vector3 position = Vector3Add(passage.feet, Around(mote.turn + 3.0f * mote.life, 0.08f + 0.10f * mote.random, tall * mote.life));
                DrawGlow(view, position, 0.032f, passage.color, 1.8f * mote.fade());
            }
        }
    }

    void DrawPeace(const FrameView &view, const Passage &passage, const float night) {
        const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.5f, 0.0f});
        DrawGlow(view, heart, passage.height * 2.0f, passage.color, (0.12f + 0.20f * night) * Wave(passage.age, 0.0f, 0.6f, 1.1f, 2.0f));
        for (int k = 0; k < 14 + 10 * passage.level; ++k) {
            const Particle mote = FromBody(passage, k, 0.15f, 1.3f, 0.95f);
            if (mote.alive()) {
                const Vector3 position = Vector3Add(mote.origin, Around(mote.turn + 2.0f * mote.life, 0.08f * mote.life,
                                                                        passage.height * (0.4f + 0.5f * mote.random) * mote.life));
                DrawGlow(view, position, 0.026f, passage.color, 1.5f * mote.fade());
            }
        }
    }
}
