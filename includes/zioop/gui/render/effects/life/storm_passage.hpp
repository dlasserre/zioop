#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"
#include "zioop/gui/render/effects/lightning.hpp"

import std;

namespace gui::render {
    inline constexpr float BOLT_FALL = 0.36f;
    inline constexpr float LAST_SPARK = 1.30f;

    void DrawStormBirth(const Lightning &lightning, const Passage &passage, float night);

    void DrawStormDeath(const Lightning &lightning, const Passage &passage, float night);
}
