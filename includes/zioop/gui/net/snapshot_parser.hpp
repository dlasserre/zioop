#pragma once

#include <nlohmann/json_fwd.hpp>

#include "zioop/gui/scene/snapshot.hpp"

import std;

namespace gui::net {
    [[nodiscard]] scene::MatrixSnapshot parseSnapshot(const nlohmann::json &response);
}
