#pragma once

#include "zioop/gui/scene/history.hpp"

import std;

namespace gui::ui {
    [[nodiscard]] std::string DescribeAction(const scene::ActionView &action, std::size_t count);
}
