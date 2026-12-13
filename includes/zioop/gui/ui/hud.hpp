#pragma once

#include <raylib.h>

#include "zioop/gui/day_cycle.hpp"
#include "zioop/gui/typography.hpp"

import std;

namespace gui::ui {
    void DrawEnvironmentPanel(const Typography &typography, const DayCycle &dayCycle, const std::string &moveKeys);
}
