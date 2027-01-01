#include <limits>

#include "zioop/game/world.hpp"
#include "zioop/game/matrix.hpp"
#include "zioop/game/utils.hpp"

import std;
import zioop.core.snapshots;
import zioop.core.errors;
import zioop.core.results;
import zioop.core.events;

namespace {
    template<typename... Ts>
    struct Overload : Ts... {
        using Ts::operator()...;
    };

    template<typename T>
    struct is_expected : std::false_type {
    };

    template<typename T, typename E>
    struct is_expected<std::expected<T, E> > : std::true_type {
    };

    template<typename T>
    inline constexpr bool is_expected_v = is_expected<std::remove_cvref_t<T> >::value;

    std::optional<core::Direction> directionFrom(const std::int64_t dx, const std::int64_t dy) {
        if (dx == 0 && dy == 0) {
            return std::nullopt;
        }
        if (std::abs(dx) > std::abs(dy)) {
            return dx > 0 ? core::Direction::East : core::Direction::West;
        }
        return dy > 0 ? core::Direction::South : core::Direction::North;
    }

    bool succeeded(std::expected<core::Result, core::Error> &result) {
        using R = core::Result;

        if (!result) {
            return false;
        }

        return std::visit(Overload{
            [](const R::Taken &r) { return r.taken; },
            [](const R::Heal &r) { return r.success; },
            [](const R::Dropped &r) { return r.success; },
            [](const R::Ritual &r) { return r.result == R::RitualStartResult::Started; },
            [](const R::Give &r) { return r.status == R::GiveStatus::Given; },
            [](const R::Attack &r) {
                return r.status == core::Result::AttackStatus::Damaged || r.status ==
                       core::Result::AttackStatus::Killed;
            },
            [](const R::Error &) { return false; },
            [](const core::Error &) { return false; },
            [](const auto &) { return true; }
        }, result->data);
    }
}

namespace game {
    constexpr int BroadcastRange = 3;
    constexpr auto SpeechDuration = std::chrono::seconds(4);

    [[nodiscard]] static constexpr std::size_t getBroadCastRange(
        std::size_t level
    ) noexcept {
        level = std::clamp(level, std::size_t{1}, std::size_t{11});
        return BroadcastRange * (11 - level + 9) / 10;
    }

    World::World(Matrix matrix)
        : m_matrix(std::move(matrix)) {
    }

    template<typename F>
    auto World::withAgent(const core::ClientId clientId, const core::AgentId agentId, F &&f) {
        using R = std::invoke_result_t<F, Agent &>;

        std::scoped_lock lock(m_stateMutex);

        auto agent = m_agentRegistry.getAgent(agentId, clientId);

        if constexpr (std::is_void_v<R>) {
            if (!agent) return false;
            std::invoke(std::forward<F>(f), *agent);
            return true;
        } else if constexpr (is_expected_v<R>) {
            if (!agent) return R{
                std::unexpected(core::Error{core::ErrorCode::AgentNotFound, std::to_underlying(agentId)})
            };
            return std::invoke(std::forward<F>(f), *agent);
        } else {
            if (!agent) return std::optional<R>{};
            return std::optional<R>{std::invoke(std::forward<F>(f), *agent)};
        }
    }

    template<typename F>
    std::expected<core::Result, core::Error> World::recordAction(
        core::ClientId clientId,
        core::AgentId agentId,
        History::Entry entry,
        F &&action
    ) {
        return withAgent(clientId, agentId, [&](Agent &agent) -> std::expected<core::Result, core::Error> {
            auto result = std::invoke(std::forward<F>(action), agent);

            entry.at = std::chrono::steady_clock::now();
            entry.success = succeeded(result);
            if (const Cell *cell = m_matrix.getCell(agent)) {
                entry.position = cell->getPosition();
            }
            agent.addHistoryEntry(entry);

            return result;
        });
    }

    void World::tick(const std::chrono::steady_clock::time_point now) {
        std::scoped_lock lock_guard(m_stateMutex);

        m_matrix.repop(now);
        checkVictoryUnlocked();
        const auto position = m_matrix.updateMysteryBoxes(now);

        for (auto &agent: m_agentRegistry.getAgents()) {
            if (agent.completeRitual(now)) {
                agent.setFullLife();
                emitUnlocked({
                    .agentId = agent.getId(),
                    .clientId = agent.getClientId(),
                    .data = core::Event::RitualCompleted{
                        .level = agent.getLevel()
                    }
                });
            }

            if (const auto rottedResources = agent.getInventory().update(now); !rottedResources.empty()) {
                emitUnlocked({
                    .agentId = agent.getId(),
                    .clientId = agent.getClientId(),
                    .data = core::Event::DeletedRottenResources{
                        .resources = rottedResources
                    }
                });
            }

            if (position) {
                emitUnlocked({
                    .agentId = agent.getId(),
                    .clientId = agent.getClientId(),
                    .data = core::Event::MysteryBoxSpawned{
                        .position = *position
                    }
                });
            }
        }
    }

    void World::emitUnlocked(core::Event event) {
        m_events.push(std::move(event));
    }

    std::vector<core::Event> World::drainEvents() {
        std::lock_guard lock(m_stateMutex);
        std::vector<core::Event> events;
        events.reserve(m_events.size());
        while (!m_events.empty()) {
            events.push_back(std::move(m_events.front()));
            m_events.pop();
        }

        return events;
    }

    std::expected<core::Result, core::Error> World::give(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::Type type,
        const core::AgentId targetId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Give, .target = targetId, .resource = type},
            [this, &targetId, &type](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                const auto target = m_agentRegistry.getAgent(targetId);

                if (!target) {
                    return std::unexpected(core::Error{
                        core::ErrorCode::TargetNotFound, std::to_underlying(targetId)
                    });
                }

                if (*target == agent) {
                    return std::unexpected(core::Error{core::ErrorCode::CantGiveYourself});
                }

                const auto cell = m_matrix.getCell(*target);
                const auto targetCell = m_matrix.getCell(agent);

                if (targetCell != cell) {
                    return std::unexpected(core::Error{core::ErrorCode::TargetTooFar, std::to_underlying(targetId)});
                }

                const core::Result::GiveStatus &result =
                        agent.getInventory().give(type, target->getInventory());
                if (result == core::Result::GiveStatus::Given) {
                    agent.give(type, targetId);
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Give{
                        .targetId = targetId,
                        .status = result,
                        .resourceType = type
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::take(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::Type type
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Take, .resource = type},
            [type, this](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                if (agent.isRitualInProgress()) {
                    return std::unexpected(core::Error{core::ErrorCode::RitualInProgress});
                }

                if (Cell *cell = m_matrix.getCell(agent)) {
                    if (!cell->contains(type)) {
                        return std::unexpected(core::Error{core::ErrorCode::ResourceNotFound});
                    }

                    if (auto resource = cell->take(agent, type)) {
                        agent.getInventory().add(std::move(*resource), Inventory::Clock::now());
                    } else {
                        return std::unexpected(core::Error{core::ErrorCode::CantTakeResource});
                    }
                } else {
                    return std::unexpected(core::Error{core::ErrorCode::CellNotFound});
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Taken{
                        .taken = true,
                        .inventory = agent.getItems()
                    }
                };
            });
    }

    std::optional<StatusAttack> World::attackRefusal(const Agent &agent, const Agent &target) {
        if (target.killed()) return StatusAttack::AlreadyKilled;
        if (agent.isRitualInProgress() || target.isRitualInProgress()) return StatusAttack::RitualInProgress;
        if (agent.getClientId() == target.getClientId()) return StatusAttack::SameOwner;
        if (
            const auto *cell = m_matrix.getCell(agent);
            !cell || cell != m_matrix.getCell(target)
        )
            return StatusAttack::TooFar;

        return std::nullopt;
    }

    void World::checkVictoryUnlocked() {
        const auto agents = m_agentRegistry.getAgents();

        if (agents.empty()) {
            m_roundStarted = false;
            return;
        }

        const auto winner = agents.front().getClientId();
        const bool alone = std::ranges::all_of(agents, [winner](const auto &agent) {
            return agent.getClientId() == winner;
        });

        if (!alone) {
            m_roundStarted = true;
            return;
        }

        if (!m_roundStarted) return;
        m_roundStarted = false;
        for (const auto &agent: agents) {
            emitUnlocked({
                .agentId = agent.getId(),
                .clientId = agent.getClientId(),
                .data = core::Event::Victory{}
            });
        }
    }

    std::expected<core::Result, core::Error> World::attack(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::AgentId targetId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Attack, .target = targetId},
            [this, &targetId](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                const auto response = [&](const core::Result::AttackStatus status) {
                    return core::Result{
                        .agentId = agent.getId(),
                        .data = core::Result::Attack{
                            .targetId = targetId,
                            .status = status,
                        }
                    };
                };

                const auto target = m_agentRegistry.getAgent(targetId);
                if (!target) {
                    return std::unexpected(core::Error(core::ErrorCode::TargetNotFound,
                        std::to_underlying(targetId)));
                }

                if (const auto status = attackRefusal(agent, *target)) {
                    return response(*status);
                }

                agent.attack(*target);
                if (target->killed()) {
                    m_matrix.removeAgent(*target);
                    emitUnlocked({
                        .agentId = targetId,
                        .clientId = target->getClientId(),
                        .data = core::Event::Died{}
                    });
                    m_agentRegistry.removeAgent(targetId);
                    return response(core::Result::AttackStatus::Killed);
                }

                emitUnlocked({
                    .agentId = target->getId(),
                    .clientId = target->getClientId(),
                    .data = core::Event::Damage{
                        .attackerId = agent.getId(),
                        .health = target->getHealth()
                    }
                });
                return response(core::Result::AttackStatus::Damaged);
            });
    }

    std::optional<World::InitPlacement> World::placeAgent(
        const core::ClientId clientId
    ) {
        Agent agent{clientId};
        const auto &agentId = agent.getId();

        auto &placed = m_agentRegistry.addAgent(std::move(agent));
        const auto position = m_matrix.addAgent(placed);

        if (!position) {
            m_agentRegistry.removeAgent(agentId);
            return std::nullopt;
        }

        return InitPlacement{.agentId = agentId, .position = *position,};
    }

    std::expected<core::Result, core::Error> World::heal(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Heal},
            [](Agent &agent) -> std::expected<core::Result, core::Error> {
                auto &inventory = agent.getInventory();

                if (!inventory.has(core::Type::MagicWater)) {
                    return std::unexpected(core::Error{core::ErrorCode::NoWaterItem});
                }

                inventory.remove(core::Type::MagicWater, 1);
                agent.heal(50);

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Heal{
                        .success = true
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::instantiateAgent(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Invocation},
            [this, &clientId](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                auto &inventory = agent.getInventory();
                const auto &index = agent.getLevel() - 1;
                auto &cost = InvocationRequirements[index];

                if (!inventory.hasAll(cost)) {
                    return std::unexpected(core::Error{core::ErrorCode::NoRequiredResources});
                }

                const auto newAgent = placeAgent(clientId);
                if (!newAgent) {
                    return std::unexpected(core::Error{core::ErrorCode::FailedToCreateMonster});
                }

                inventory.remove(cost);

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Invocation{
                        .spawnedAgentId = newAgent->agentId,
                        .position = newAgent->position
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::initClient(
        const core::ClientId clientId
    ) {
        std::scoped_lock lock(m_stateMutex);

        const auto &placement = placeAgent(clientId);
        if (!placement) {
            return std::unexpected(core::Error{core::ErrorCode::CantInitClient});
        }

        return core::Result{
            .agentId = placement->agentId,
            .data = core::Result::Hello{
                .position = {.x = placement->position.x, .y = placement->position.y},
            }
        };
    }

    std::expected<core::Result, core::Error> World::broadcast(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const std::string &message
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Broadcast},
            [&](Agent &speaker) -> std::expected<core::Result, core::Error> {
                const auto *cell = m_matrix.getCell(speaker);
                if (!cell) {
                    return std::unexpected(core::Error{core::ErrorCode::CellNotFound});
                }
                const auto [x, y] = cell->getPosition();
                speaker.say(message, std::chrono::steady_clock::now() + SpeechDuration);

                for (auto &agent: m_agentRegistry.getAgents()) {
                    const auto *agentCell = m_matrix.getCell(agent);
                    if (agent.getId() == agentId || !agentCell) {
                        continue;
                    }
                    const auto position = agentCell->getPosition();
                    const auto dx = static_cast<long long>(x) - static_cast<long long>(position.x);
                    const auto dy = static_cast<long long>(y) - static_cast<long long>(position.y);

                    if (std::max<std::size_t>(std::abs(dx), std::abs(dy)) > getBroadCastRange(speaker.getLevel()))
                        continue;

                    emitUnlocked({
                        .agentId = agent.getId(),
                        .clientId = agent.getClientId(),
                        .data = core::Event::Message{
                            .speakerId = agentId,
                            .direction = directionFrom(dx, dy),
                            .message = message
                        }
                    });
                }

                return core::Result{
                    .agentId = speaker.getId(),
                    .data = core::Result::Broadcast{}
                };
            });
    }

    std::expected<core::Result, core::Error> World::move(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::Direction direction
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Move},
            [&](Agent &agent) -> std::expected<core::Result, core::Error> {
                if (agent.isRitualInProgress()) {
                    return std::unexpected(core::Error{core::ErrorCode::RitualInProgress});
                }
                const auto position = m_matrix.moveAgent(agent, direction);

                if (!position) {
                    return std::unexpected(position.error());
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Move{
                        .position = *position
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::drop(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const std::vector<core::InventoryResource> &resources
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Drop},
            [&resources, this](Agent &agent) -> std::expected<core::Result, core::Error> {
                auto &inventory = agent.getInventory();

                ResourceCount required{};

                for (const auto &[type, quantity]: resources) {
                    const auto index = std::to_underlying(type);
                    if (index < 0 || index >= ResourceKind) {
                        return std::unexpected(core::Error{core::ErrorCode::InvalidPayload});
                    }
                    if (quantity > std::numeric_limits<std::size_t>::max() - required[index]) {
                        return std::unexpected(core::Error{core::ErrorCode::InvalidPayload});
                    }
                    required[index] += quantity;
                }

                if (!inventory.hasAll(required)) {
                    return std::unexpected(core::Error{core::ErrorCode::NotEnoughResources});
                }

                auto *cell = m_matrix.getCell(agent);
                if (!cell) return std::unexpected(core::Error{core::ErrorCode::CellNotFound});

                for (const auto &[type, quantity]: resources) {
                    inventory.remove(type, quantity);
                    cell->addResource(type, quantity);
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Dropped{
                        .success = true
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::inventory(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return withAgent(clientId, agentId, [](const Agent &agent) -> std::expected<core::Result, core::Error> {
            const auto &items = agent.getItems();

            return core::Result{
                .agentId = agent.getId(),
                .data = core::Result::Inventory{
                    .inventory = items
                }
            };
        });
    }

    std::expected<core::Result, core::Error> World::ritual(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Ritual},
            [&](Agent &agent) -> std::expected<core::Result, core::Error> {
                if (agent.isRitualInProgress()) {
                    return std::unexpected(core::Error{core::ErrorCode::RitualAlreadyInProgress});
                }

                const auto duration = RitualTimePerLevel * (agent.getLevel() + 1);
                if (!agent.startRitual(duration, std::chrono::steady_clock::now())) {
                    return std::unexpected(core::Error{core::ErrorCode::NotEnoughResources});
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Ritual{
                        .result = core::Result::RitualStartResult::Started
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::look(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::Direction direction
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::Look},
            [&](Agent &agent) -> std::expected<core::Result, core::Error> {
                const auto &origin = m_matrix.getCell(agent);
                if (!origin) {
                    return std::unexpected(core::Error{core::ErrorCode::CellNotFound});
                }
                const auto positions = m_matrix.getVisiblePositions(
                    origin->getPosition(),
                    direction,
                    agent.getLevel()
                );
                auto response = core::Result::Look();
                for (const auto &position: positions) {
                    const auto *cell = m_matrix.getCell(position);

                    if (!cell) {
                        continue;
                    }

                    core::Result::ObservedCell observed{
                        .position = position,
                        .resources = {},
                        .agents = {}
                    };

                    for (const auto &resource: cell->getResources()) {
                        observed.resources.push_back({
                            .type = resource.second.type
                        });
                    }

                    for (const auto &monster: cell->getAgents()) {
                        if (agent.getId() == monster->getId()) {
                            continue;
                        }
                        observed.agents.push_back(core::Result::ObservedAgent{
                            .id = monster->getId(),
                            .level = monster->getLevel(),
                            .health = monster->getHealth()
                        });
                    }
                    response.cells.push_back(observed);
                }

                agent.recordLook(direction);

                return core::Result{
                    .agentId = agent.getId(),
                    .data = std::move(response)
                };
            });
    }

    std::expected<core::HistorySnapshot, core::Error> World::getHistory(
        const core::AgentId agentId,
        const std::size_t afterId
    ) {
        std::scoped_lock lock(m_stateMutex);

        const auto &agent = m_agentRegistry.getAgent(agentId);
        if (!agent) {
            return std::unexpected(core::Error{core::ErrorCode::AgentNotFound, std::to_underlying(agentId)});
        }

        return core::HistorySnapshot{
            .agentId = agentId,
            .now = std::chrono::steady_clock::now(),
            .entries = agent->getHistory(afterId)
               | std::views::transform([](const auto &entry) -> core::HistoryEntrySnapshot {
                   return toSnapshot(entry);
               })
               | std::ranges::to<std::vector>()
        };
    }

    core::MatrixSnapshot World::getMatrix() {
        std::scoped_lock lock_guard(m_stateMutex);

        const auto now = std::chrono::steady_clock::now();
        core::MatrixSnapshot result{
            .sizeX = m_matrix.getSizeX(),
            .sizeY = m_matrix.getSizeY()
        };

        const auto agents = m_agentRegistry.getAgents();

        for (auto &cell: m_matrix.getCells()) {
            for (const auto &[index, resource]: cell.getResources()) {
                result.resources.push_back({
                    .position = cell.getPosition(),
                    .subCell = index,
                    .type = resource.type,
                    .expiresAt = resource.expiresAt
                });
            }
            if (const auto &box = cell.getMysteryBox()) {
                result.boxes.push_back({
                    .id = box->getId(),
                    .position = cell.getPosition(),
                    .type = box->getType()
                });
            }
        }

        result.agents.append_range(
            agents | std::views::transform([&](const auto &agent) -> core::AgentSnapshot {
                return toSnapshot(agent,m_matrix.getCell(agent), now);
            })
        );

        return result;
    }

    std::optional<std::chrono::steady_clock::time_point> World::reserve(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const GameCommand command
    ) {
        return withAgent(clientId, agentId, [&](Agent &agent) {
            return agent.reserve(
                commandDuration(command),
                std::chrono::steady_clock::now());
        });
    }

    std::optional<core::ClientId> World::getAgentClientId(const core::AgentId agentId) {
        std::scoped_lock lock_guard(m_stateMutex);
        const auto agent = m_agentRegistry.getAgent(agentId);
        return agent ? std::optional{agent->getClientId()} : std::nullopt;
    }

    void World::removeClientAgent(const core::ClientId clientId) {
        std::scoped_lock lock_guard(m_stateMutex);

        for (const auto& agent: m_agentRegistry.getAgents(clientId)) {
            m_matrix.removeAgent(agent);
        }
        m_agentRegistry.removeAgents(clientId);
    }
}
