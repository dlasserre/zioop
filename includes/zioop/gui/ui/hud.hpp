#pragma once

#include <raylib.h>

#include "zioop/gui/world/day_cycle.hpp"
#include "zioop/gui/ui/typography.hpp"

import std;

namespace gui::ui {
    void DrawEnvironmentPanel(const Typography &typography, const world::DayCycle &dayCycle, const std::string &moveKeys);
}
