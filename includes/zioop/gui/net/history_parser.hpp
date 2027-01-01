#pragma once

#include <nlohmann/json_fwd.hpp>

#include "zioop/gui/scene/history.hpp"

import std;

namespace gui::net {
    [[nodiscard]] scene::HistoryBatch parseHistory(const nlohmann::json &response);
}
