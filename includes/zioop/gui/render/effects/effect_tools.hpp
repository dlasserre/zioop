#pragma once

#include "zioop/gui/frame_view.hpp"

import std;


// Small tools shared by the effects.
namespace gui::render {
    // From 0 to 1, slow at both ends.
    [[nodiscard]] float Ramp(float value, float from, float to);

    // Rises, then falls back to 0.
    [[nodiscard]] float Wave(float value, float start, float full, float fade, float end);

    [[nodiscard]] Vector3 Around(float angle, float radius, float height);

    // The place of every bone of a detailed monster, for its pose of this picture.
    [[nodiscard]] std::vector<Vector3> BonePlaces(const FrameView &view, const scene::AgentMotion &motion, Vector3 feet);

    void DrawGlow(const FrameView &view, Vector3 position, float size, Color color, float strength);

    // A thin flake that tumbles in the air.
    void DrawFlake(Vector3 middle, float size, float spin, Color color);

    // A flat band through these points that always faces the eye, soft on its sides. Its width changes on the way.
    void DrawBand(const FrameView &view, std::span<const Vector3> points, std::span<const float> widths, Color color);

    // A ring that lies on the ground and follows its bumps.
    void DrawGroundRing(const FrameView &view, Vector3 center, float radius, float width, Color color);
}
