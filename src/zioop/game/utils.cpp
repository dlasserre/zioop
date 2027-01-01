#include "zioop/game/utils.hpp"
#include "zioop/game/cell.hpp"

import zioop.core.snapshots;

namespace game {

    core::AgentSnapshot toSnapshot(const Agent& agent, const Cell* cell, const Clock::time_point now) {
        const Agent::GivenCounter &counter = agent.getGivenCounter();
        const auto lastAction = agent.getLastSuccess();

        return {
            .agentId = agent.getId(),
            .teamId = agent.getClientId(),
            .health = agent.getHealth(),
            .level = agent.getLevel(),
            .position = cell ? cell->getPosition() : core::Position{},
            .subCell = cell ? cell->getSubCell(agent).value_or(0) : 0,
            .inventory = agent.getItems(),
            .message = agent.getSpeech(now),
            .ritual = agent.isRitualInProgress(),
            .lookDirection = agent.getLookDirection(),
            .lookCount = agent.getLookCount(),
            .attackTarget = agent.getAttackTarget(),
            .attackCount = agent.getAttackCount(),
            .give = {
                .counter = counter.counter,
                .targetId = counter.targetId,
                .resource = counter.resource
            },
            .action = lastAction ? std::optional{lastAction->type} : std::nullopt,
            .actionCount = lastAction ? lastAction->id : 0
        };
    }

    core::HistoryEntrySnapshot toSnapshot(const History::Entry& entry) {
        return {
            .id = entry.id,
            .type = entry.type,
            .at = entry.at,
            .position = entry.position,
            .success = entry.success,
            .target = entry.target,
            .resource = entry.resource,
        };
    }
}
