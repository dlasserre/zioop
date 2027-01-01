#pragma once

#include "zioop/gui/render/effects/life/passage.hpp"
#include "zioop/gui/render/effects/lightning.hpp"

import std;

namespace gui::render {
    inline constexpr float BoltFall = 0.36f;
    inline constexpr float LastSpark = 1.30f;

    void drawStormBirth(const Lightning &lightning, const Passage &passage, float night);

    void drawStormDeath(const Lightning &lightning, const Passage &passage, float night);
}
