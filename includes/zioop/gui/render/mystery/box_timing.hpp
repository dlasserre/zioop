#pragma once

#include <raylib.h>

#include "zioop/gui/scene/mystery_boxes.hpp"

import std;

namespace gui::render {
    using BoxClip = scene::MysteryBox::Clip;

    inline constexpr float BuiltAt = 1.85f;
    inline constexpr float OpenedAt = 0.78f;
    inline constexpr float ClosedAt = 1.10f;
    inline constexpr float CaughtAt = 1.10f;

    struct BoxStyle {
        Color color;
        Color pale;
        int rays;
        int sparks;
        float force;
    };

    [[nodiscard]] const BoxStyle &styleOf(const scene::MysteryBox &box);

    [[nodiscard]] Color giftColor(int type);

    [[nodiscard]] float awake(const scene::MysteryBox &box);

    [[nodiscard]] float opened(const scene::MysteryBox &box);

    [[nodiscard]] float sinceBurst(const scene::MysteryBox &box);

    [[nodiscard]] float fadingFlash(float since, float speed = 5.0f);

    [[nodiscard]] float giftSize(float age);
}
