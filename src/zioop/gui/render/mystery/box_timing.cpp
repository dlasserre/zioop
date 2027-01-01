#include "zioop/gui/render/mystery/box_timing.hpp"

#include "zioop/gui/render/effects/effect_tools.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr std::array<BoxStyle, 3> styles{{
            {{70, 190, 255, 255}, {200, 238, 255, 255}, 7, 14, 0.75f},
            {{175, 95, 255, 255}, {232, 210, 255, 255}, 10, 22, 0.95f},
            {{255, 170, 50, 255}, {255, 236, 190, 255}, 14, 34, 1.2f}
        }};

        constexpr std::array<Color, 4> giftColors{{
            {255, 92, 70, 255}, {255, 150, 200, 255}, {255, 140, 60, 255}, {80, 175, 255, 255}
        }};
    }

    const BoxStyle &StyleOf(const scene::MysteryBox &box) {
        return styles[box.rarity];
    }

    Color GiftColor(const int type) {
        return giftColors[static_cast<std::size_t>(std::clamp(type, 0, 3))];
    }

    float Awake(const scene::MysteryBox &box) {
        return box.clip == BoxClip::Spawn ? Ramp(box.age, 0.3f, 1.8f) : box.clip == BoxClip::Despawn ? 1.0f - Ramp(box.age, 0.2f, 1.2f) : 1.0f;
    }

    float Opened(const scene::MysteryBox &box) {
        switch (box.clip) {
            case BoxClip::Open: return Ramp(box.age, 0.70f, 1.0f);
            case BoxClip::OpenIdle:
            case BoxClip::Give: return 1.0f;
            case BoxClip::Despawn: return box.previous == BoxClip::Idle ? 0.0f : 1.0f - Ramp(box.age, 0.0f, 0.35f);
            default: return 0.0f;
        }
    }

    float SinceBurst(const scene::MysteryBox &box) {
        switch (box.clip) {
            case BoxClip::Spawn: return box.age - BUILT_AT;
            case BoxClip::Idle: return box.previous == BoxClip::Spawn ? box.previousAge + box.age - BUILT_AT : -1.0f;
            case BoxClip::Open: return box.age - OPENED_AT;
            case BoxClip::Despawn: return box.age - CLOSED_AT;
            default: return -1.0f;
        }
    }

    float FadingFlash(const float since, const float speed) {
        return since < 0.0f ? 0.0f : std::exp(-since * speed);
    }

    float GiftSize(const float age) {
        return Wave(age, 0.12f, 0.40f, 1.05f, 1.20f);
    }
}
