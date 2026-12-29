#include "zioop/gui/render/effects/lightning.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"

import std;


namespace gui::render {
    static constexpr float ShapesPerSecond = 22.0f; // An arc keeps its shape for a very short time.
    static constexpr Color Deep{25, 95, 235, 255};

    void Lightning::arc(const Vector3 from, const Vector3 to, const float width, const float wander, const int seed,
                        const float strength) const {
        if (strength <= 0.02f) {
            return;
        }
        const Vector3 along = Vector3Subtract(to, from);
        const float length = Vector3Length(along);
        const int steps = std::clamp(static_cast<int>(length / 0.045f), 4, 18);
        const int shape = seed + static_cast<int>(m_view.elapsed * ShapesPerSecond) * 7;
        Vector3 last = from;
        for (int k = 1; k <= steps; ++k) {
            const float part = static_cast<float>(k) / static_cast<float>(steps);
            const float loose = k < steps ? wander * length * std::sqrt(std::sin(PI * part)) : 0.0f;
            const auto jitter = [&](const int axis) { return (hash01(shape, k, 911 + axis) - 0.5f) * loose; };
            const Vector3 next = Vector3Add(Vector3Lerp(from, to, part), {jitter(0), jitter(1), jitter(2)});
            segment(last, next, width, strength);
            last = next;
        }
    }

    void Lightning::glow(const Vector3 position, const float size, const Color color, const float strength) const {
        if (m_light) {
            DrawBillboard(m_view.camera, m_view.assets.glow(), position, size, Fade(color, std::min(strength, 1.0f)));
        }
    }

    void Lightning::segment(const Vector3 from, const Vector3 to, const float width, const float strength) const {
        if (m_light) {
            ribbon(from, to, width * 1.7f, Fade(Cold, 0.55f * strength));
            ribbon(from, to, width * 0.55f, Fade(Core, strength));
        } else {
            ribbon(from, to, width * 1.5f, Fade(Deep, 0.55f * strength));
        }
    }

    // The middle row of the round glow, stretched: soft on both sides, even from end to end.
    void Lightning::ribbon(const Vector3 from, const Vector3 to, const float width, const Color color) const {
        const Vector3 along = Vector3Subtract(to, from);
        const Vector3 toEye = Vector3Subtract(m_view.camera.position, from);
        const Vector3 side = Vector3Scale(Vector3Normalize(Vector3CrossProduct(along, toEye)), width * 0.5f);
        // Each piece goes a little further than its end, to hide the corners.
        const Vector3 more = Vector3Scale(Vector3Normalize(along), width * 0.12f);
        const Vector3 start = Vector3Subtract(from, more);
        const Vector3 end = Vector3Add(to, more);
        const auto corner = [](const Vector3 point, const float v) {
            rlTexCoord2f(0.5f, v);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(m_view.assets.glow().id);
        rlBegin(RL_QUADS);
        rlColor4ub(color.r, color.g, color.b, color.a);
        corner(Vector3Subtract(start, side), 0.0f);
        corner(Vector3Add(start, side), 1.0f);
        corner(Vector3Add(end, side), 1.0f);
        corner(Vector3Subtract(end, side), 0.0f);
        rlEnd();
        rlSetTexture(0);
    }
}
