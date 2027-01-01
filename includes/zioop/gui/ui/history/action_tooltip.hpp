#pragma once

#include "zioop/gui/scene/history.hpp"
#include "zioop/gui/ui/typography.hpp"

import std;

namespace gui::ui {
    struct ActionTooltip {
        const scene::ActionView &action;
        std::size_t count;
        std::int64_t age;
    };

    void drawActionTooltip(const Typography &typography, const ActionTooltip &tooltip, Vector2 anchor);
}
