#pragma once

#include "zioop/gui/ui/agent/speech.hpp"

import std;

namespace gui::ui {
    struct CalloutPlace {
        float rise;
        bool right;
    };

    inline constexpr std::array<CalloutPlace, 14> CalloutPlaces{{
        {34, true}, {34, false}, {80, true}, {80, false}, {126, true}, {126, false},
        {4, true}, {4, false}, {172, true}, {172, false}, {-56, true}, {-56, false},
        {-110, true}, {-110, false}
    }};

    struct Callout {
        Vector2 badge{};
        Vector2 elbow{};
        Vector2 end{};
        Rectangle text{};
        bool right{true};
    };

    [[nodiscard]] Callout makeCallout(Vector2 badge, const Speech &speech, CalloutPlace place);

    [[nodiscard]] Rectangle calloutBounds(const Callout &callout);

    [[nodiscard]] float hiddenCost(const Callout &callout, Rectangle screen, std::span<const Rectangle> taken);

    void drawPointer(const Callout &callout, Color color);
}
