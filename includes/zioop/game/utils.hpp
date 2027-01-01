#pragma once

#include "zioop/game/agent.hpp"
#include "zioop/game/history.hpp"

import zioop.core.snapshots;

namespace game {

    [[nodiscard]] core::AgentSnapshot toSnapshot(const Agent& agent, const Cell* cell, Clock::time_point now);

    [[nodiscard]] core::HistoryEntrySnapshot toSnapshot(const History::Entry& entry);

}