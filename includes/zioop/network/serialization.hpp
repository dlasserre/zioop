#pragma once

#include <nlohmann/json.hpp>

import zioop.core.results;
import zioop.core.events;
import zioop.core.snapshots;

namespace network {

    [[nodiscard]] nlohmann::json serialize(const core::Result &resource);

    [[nodiscard]] nlohmann::json serialize(const core::Event &event);

    [[nodiscard]] nlohmann::json serialize(const core::MatrixSnapshot &snapshot);

    [[nodiscard]] nlohmann::json serialize(const core::HistorySnapshot &snapshot);
}
