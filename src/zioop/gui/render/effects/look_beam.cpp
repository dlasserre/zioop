#include "zioop/gui/render/effects/look_beam.hpp"

#include <raymath.h>

#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/render/effects/look.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"

import std;


namespace gui::render {
    void DrawLookBeams(const FrameView &view) {
        const bool active = std::ranges::any_of(view.scene.motions() | std::views::values, [](const scene::AgentMotion &motion) {
            return motion.lookTime >= 0.0f;
        });
        if (!active) {
            return;
        }

        const AdditiveScope additive;

        for (const auto &[id, motion]: view.scene.motions()) {
            if (motion.lookTime < 0.0f) {
                continue;
            }

            const float fade = LookFade(motion.lookTime);
            const float extend = std::min(motion.lookTime / 0.25f, 1.0f);
            const float length = LookLength(motion.level) * extend;
            const float spread = std::max(0.25f, static_cast<float>(motion.level) - 0.6f) * 0.7f * extend;
            const Color tint = ColorBrightness(AgentColor(id), 0.35f);

            const Vector3 eye = EyePosition(view, motion);
            const float groundAtEnd = view.terrain.heightAt(
                eye.x + motion.lookDirection.x * length,
                eye.z + motion.lookDirection.z * length
            );
            const Vector3 end{
                eye.x + motion.lookDirection.x * length,
                std::max(groundAtEnd + 0.08f, eye.y - 0.25f),
                eye.z + motion.lookDirection.z * length
            };

            DrawCylinderEx(eye, end, 0.02f, spread, 24, Fade(tint, 0.10f * fade));
            DrawCylinderEx(eye, end, 0.01f, spread * 0.45f, 16, Fade(WHITE, 0.10f * fade));

            const float sweep = std::fmod(motion.lookTime * 1.6f, 1.0f);
            DrawBillboard(view.camera, view.assets.glow(), Vector3Lerp(eye, end, sweep), 0.25f + spread * sweep,
                          Fade(tint, 0.35f * fade));

            DrawBillboard(view.camera, view.assets.glow(), {end.x, groundAtEnd + 0.05f, end.z}, spread * 2.6f,
                          Fade(tint, 0.45f * fade));
            DrawBillboard(view.camera, view.assets.glow(), eye, 0.14f, Fade(WHITE, 0.9f * fade));
        }
    }
}
