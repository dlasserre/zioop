#pragma once

#include <raylib.h>

#include "zioop/gui/scene/mystery_boxes.hpp"

import std;

namespace gui::render {
    using BoxClip = scene::MysteryBox::Clip;

    inline constexpr float BUILT_AT = 1.85f;
    inline constexpr float OPENED_AT = 0.78f;
    inline constexpr float CLOSED_AT = 1.10f;
    inline constexpr float CAUGHT_AT = 1.10f;

    struct BoxStyle {
        Color color;
        Color pale;
        int rays;
        int sparks;
        float force;
    };

    [[nodiscard]] const BoxStyle &StyleOf(const scene::MysteryBox &box);

    [[nodiscard]] Color GiftColor(int type);

    [[nodiscard]] float Awake(const scene::MysteryBox &box);

    [[nodiscard]] float Opened(const scene::MysteryBox &box);

    [[nodiscard]] float SinceBurst(const scene::MysteryBox &box);

    [[nodiscard]] float FadingFlash(float since, float speed = 5.0f);

    [[nodiscard]] float GiftSize(float age);
}
