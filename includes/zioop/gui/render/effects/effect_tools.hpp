#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    [[nodiscard]] float Ramp(float value, float from, float to);

    [[nodiscard]] float Wave(float value, float start, float full, float fade, float end);

    [[nodiscard]] Vector3 Around(float angle, float radius, float height);

    [[nodiscard]] float AttackTime(const scene::AgentMotion &motion);

    [[nodiscard]] std::vector<Vector3> BonePlaces(const FrameView &view, const scene::AgentMotion &motion, Vector3 feet);

    void DrawGlow(const FrameView &view, Vector3 position, float size, Color color, float strength);

    void DrawFlake(Vector3 middle, float size, float spin, Color color);

    void DrawBand(const FrameView &view, std::span<const Vector3> points, std::span<const float> widths, Color color);

    void DrawGroundRing(const FrameView &view, Vector3 center, float radius, float width, Color color);
}
