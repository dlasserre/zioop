#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;


namespace gui::render {
    [[nodiscard]] float ramp(float value, float from, float to);

    [[nodiscard]] float wave(float value, float start, float full, float fade, float end);

    [[nodiscard]] Vector3 around(float angle, float radius, float height);

    [[nodiscard]] float attackTime(const scene::AgentMotion &motion);

    [[nodiscard]] std::vector<Vector3> bonePlaces(const FrameView &view, const scene::AgentMotion &motion, Vector3 feet);

    void drawGlow(const FrameView &view, Vector3 position, float size, Color color, float strength);

    void drawFlake(Vector3 middle, float size, float spin, Color color);

    void drawBand(const FrameView &view, std::span<const Vector3> points, std::span<const float> widths, Color color);

    void drawGroundRing(const FrameView &view, Vector3 center, float radius, float width, Color color);
}
