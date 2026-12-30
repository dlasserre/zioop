#pragma once

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/typography.hpp"


namespace gui::ui {
    // Lost and gained life, written above the monsters while they fight.
    void DrawCombatNumbers(const FrameView &view, const Typography &typography);
}
