#include <limits>

#include "zioop/game/world.hpp"
#include "zioop/game/matrix.hpp"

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
            return dx > 0 ? core::Direction::EAST : core::Direction::WEST;
        }
        return dy > 0 ? core::Direction::SOUTH : core::Direction::NORTH;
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
            [](const R::Ritual &r) { return r.result == R::RitualStartResult::STARTED; },
            [](const R::Attack &r) {
                return r.status == core::Result::AttackStatus::DAMAGED || r.status ==
                       core::Result::AttackStatus::KILLED;
            },
            [](const R::Error &) { return false; },
            [](const core::Error &) { return false; },
            [](const auto &) { return true; }
        }, result->data);
    }
}

namespace game {
    constexpr int DAMAGE = 2;
    constexpr int BROADCAST_RANGE = 3;
    constexpr auto SpeechDuration = std::chrono::seconds(4);

    [[nodiscard]] static constexpr std::size_t getBroadCastRange(
        std::size_t level
    ) noexcept {
        level = std::clamp(level, std::size_t{1}, std::size_t{11});
        return BROADCAST_RANGE * (11 - level + 9) / 10;
    }

    World::World(Matrix matrix)
        : m_matrix(std::move(matrix)) {
    }

    std::size_t World::countMonsters(const core::ClientId clientId) {
        std::scoped_lock lock(m_stateMutex);

        return std::ranges::count_if(m_agents, [&](const auto &agent) {
            return agent.second.getClientId() == clientId;
        });
    }

    Agent *World::findAgentUnlocked(const core::AgentId agentId) {
        const auto it = m_agents.find(agentId);
        return it == m_agents.end() ? nullptr : &it->second;
    }

    Agent *World::findAgentUnlocked(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        const auto agent = findAgentUnlocked(agentId);
        return agent && agent->getClientId() == clientId ? agent : nullptr;
    }

    void World::removeAgentUnlocked(Agent &agent, RemovalEvent auto event) {
        const auto &agentId = agent.getId();
        const auto &clientId = agent.getClientId();

        m_matrix.removeAgent(agent);

        emitUnlocked({
            .agentId = agentId,
            .clientId = clientId,
            .data = event
        });

        std::erase_if(m_agents.at(agentId), [agentId](const auto &a) {
            return a->getId() == agentId;
        });
    }

    template<typename F>
    auto World::withAgent(const core::ClientId clientId, const core::AgentId agentId, F &&f) {
        using R = std::invoke_result_t<F, Agent &>;

        std::scoped_lock lock(m_stateMutex);

        auto agent = findAgentUnlocked(clientId, agentId);

        if constexpr (std::is_void_v<R>) {
            if (!agent) return false;
            std::invoke(std::forward<F>(f), *agent);
            return true;
        } else if constexpr (is_expected_v<R>) {
            if (!agent) return R{std::unexpected(core::Error{core::ErrorCode::AGENT_NOT_FOUND})};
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

        for (auto &agent: m_agents | std::views::values) {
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
        return recordAction(clientId, agentId, {.type = GameCommand::GIVE, .target = targetId},
            [this, &targetId, &type](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                const auto target = findAgentUnlocked(targetId);

                if (!target) {
                    return std::unexpected(core::Error{core::ErrorCode::TARGET_NOT_FOUND});
                }

                if (*target == agent) {
                    return std::unexpected(core::Error{core::ErrorCode::CANT_GIVE_YOURSELF});
                }

                const auto cell = m_matrix.getCell(*target);
                const auto targetCell = m_matrix.getCell(agent);

                if (targetCell != cell) {
                    return std::unexpected(core::Error{core::ErrorCode::TARGET_TOO_FAR});
                }

                const core::Result::GiveStatus &result =
                        agent.getInventory().give(type, target->getInventory());
                if (result == core::Result::GiveStatus::GIVEN) {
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
        return recordAction(clientId, agentId, {.type = GameCommand::TAKE, .resource = type},
            [type, this](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                if (agent.isRitualInProgress()) {
                    return std::unexpected(core::Error{core::ErrorCode::RITUAL_IN_PROGRESS});
                }

                if (Cell *cell = m_matrix.getCell(agent)) {
                    if (!cell->contains(type)) {
                        return std::unexpected(core::Error{core::ErrorCode::RESOURCE_NOT_FOUND});
                    }

                    if (auto resource = cell->take(agent, type)) {
                        agent.getInventory().add(std::move(*resource), Inventory::Clock::now());
                    } else {
                        return std::unexpected(core::Error{core::ErrorCode::CANT_TAKE_RESOURCE});
                    }
                } else {
                    return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});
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

    std::optional<core::ClientId> World::findOwnerUnlocked(const core::AgentId agentId) {
        if (const auto agent = findAgentUnlocked(agentId)) {
            return agent->getClientId();
        }
        return std::nullopt;
    }

    std::optional<StatusAttack> World::attackRefusal(const Agent &agent, const Agent &target) {
        if (target.killed()) return StatusAttack::ALREADY_KILLED;
        if (agent.isRitualInProgress() || target.isRitualInProgress()) return StatusAttack::RITUAL_IN_PROGRESS;
        if (agent.getClientId() == target.getClientId()) return StatusAttack::SAME_OWNER;
        if (agent.getLevel() < target.getLevel()) return StatusAttack::TARGET_TOO_STRONG;
        if (
            const auto *cell = m_matrix.getCell(agent);
            !cell || cell != m_matrix.getCell(target)
        )
            return StatusAttack::TOO_FAR;

        return std::nullopt;
    }

    void World::checkVictoryUnlocked() {
        if (m_agents.empty()) {
            m_roundStarted = false;
            return;
        }

        const auto winner = m_agents.begin()->second.getClientId();
        const bool alone = std::ranges::all_of(m_agents | std::views::values, [winner](const auto &agent) {
            return agent.getClientId() == winner;
        });

        if (!alone) {
            m_roundStarted = true;
            return;
        }

        if (!m_roundStarted) return;
        m_roundStarted = false;
        for (const auto &agent: m_agents | std::views::values) {
            emitUnlocked({
                .agentId = agent.getId(),
                .clientId = agent.getClientId(),
                .data = core::Event::Victory{}
            });
        }
        std::println("victory !");
    }

    std::expected<core::Result, core::Error> World::attack(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::AgentId targetId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::ATTACK, .target = targetId},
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

                const auto target = findAgentUnlocked(targetId);
                if (!target) {
                    return std::unexpected(core::Error(core::ErrorCode::TARGET_NOT_FOUND));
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
                    m_agents.erase(targetId);
                    return response(core::Result::AttackStatus::KILLED);
                }

                emitUnlocked({
                    .agentId = target->getId(),
                    .clientId = target->getClientId(),
                    .data = core::Event::Damage{
                        .attackerId = agent.getId(),
                        .health = target->getHealth()
                    }
                });
                return response(core::Result::AttackStatus::DAMAGED);
            });
    }

    std::optional<World::InitPlacement> World::placeAgent(
        const core::ClientId clientId
    ) {
        Agent agent{clientId};
        const auto &agentId = agent.getId();

        auto &placed = m_agents.emplace(agentId, std::move(agent)).first->second;
        const auto position = m_matrix.addAgent(placed);

        if (!position) {
            m_agents.erase(agentId);
            return std::nullopt;
        }

        return InitPlacement{.agentId = agentId, .position = *position,};
    }

    std::expected<core::Result, core::Error> World::heal(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::HEAL},
            [](Agent &agent) -> std::expected<core::Result, core::Error> {
            auto &inventory = agent.getInventory();

            if (!inventory.has(core::Type::MAGIC_WATER)) {
                return std::unexpected(core::Error{core::ErrorCode::NO_WATER_ITEM});
            }

            inventory.remove(core::Type::MAGIC_WATER, 1);
            agent.setFullLife();

            return core::Result{
                .agentId = agent.getId(),
                .data = core::Result::Heal{
                    .success = true
                }
            };
        });
    }

    std::expected<core::Result, core::Error> World::instanciatAgent(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::INVOCATION},
            [this, &clientId](Agent &agent)
                -> std::expected<core::Result, core::Error> {
                auto &inventory = agent.getInventory();
                const auto &index = agent.getLevel() - 1;
                auto &cost = requirementsAgentInvocation[index];

                if (!inventory.hasAll(cost)) {
                    return std::unexpected(core::Error{core::ErrorCode::NO_REQUIRED_RESOURCES});
                }

                const auto newAgent = placeAgent(clientId);
                if (!newAgent) {
                    return std::unexpected(core::Error{core::ErrorCode::FAILED_TO_CREATE_MONSTER});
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
            return std::unexpected(core::Error{core::ErrorCode::CANT_INIT_CLIENT});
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
        return recordAction(clientId, agentId, {.type = GameCommand::BROADCAST},
            [&](Agent &speaker) -> std::expected<core::Result, core::Error> {
            const auto *cell = m_matrix.getCell(speaker);
            if (!cell) {
                return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});
            }
            const auto [x, y] = cell->getPosition();
            speaker.say(message, std::chrono::steady_clock::now() + SpeechDuration);

            for (auto &agent: m_agents | std::views::values) {
                const auto *agentCell = m_matrix.getCell(agent);
                if (agent.getId() == agentId || !agentCell) {
                    continue;
                }
                const auto position = agentCell->getPosition();
                const auto dx = static_cast<long long>(x) - static_cast<long long>(position.x);
                const auto dy = static_cast<long long>(y) - static_cast<long long>(position.y);

                if (std::max<std::size_t>(std::abs(dx), std::abs(dy)) > getBroadCastRange(speaker.getLevel())) continue;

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
        return recordAction(clientId, agentId, {.type = GameCommand::MOVE},
            [&](Agent &agent) -> std::expected<core::Result, core::Error> {
                if (agent.isRitualInProgress()) {
                    return std::unexpected(core::Error{core::ErrorCode::RITUAL_ALREADY_IN_PROGRESS});
                }
                const auto position = m_matrix.moveAgent(agent, direction);

                if (!position) {
                    return std::unexpected(core::Error{core::ErrorCode::FAILED_TO_MOVE});
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Move{
                        .position = position
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::drop(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const std::vector<core::InventoryResource> &resources
    ) {
        return recordAction(clientId, agentId, {.type = GameCommand::DROP},
            [&resources, this](Agent &agent) -> std::expected<core::Result, core::Error> {
                auto &inventory = agent.getInventory();

                ResourceCount required{};

                for (const auto &[type, quantity]: resources) {
                    const auto index = std::to_underlying(type);
                    if (index < 0 || index >= RESOURCE_KIND) {
                        return std::unexpected(core::Error{core::ErrorCode::INVALID_PAYLOAD});
                    }
                    if (quantity > std::numeric_limits<std::size_t>::max() - required[index]) {
                        return std::unexpected(core::Error{core::ErrorCode::INVALID_PAYLOAD});
                    }
                    required[index] += quantity;
                }

                if (!inventory.hasAll(required)) {
                    return std::unexpected(core::Error{core::ErrorCode::NOT_ENOUGH_RESOURCES});
                }

                auto *cell = m_matrix.getCell(agent);
                if (!cell) return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});

                for (const auto &[type, quantity]: resources) {
                    inventory.remove(type, quantity);
                    // @todo il faut supprimer le pointer vers la cell depuis la resource, ca n'a pas de sens... Une resource ignore sa position.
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
        return recordAction(clientId, agentId, {.type = GameCommand::RITUAL},
            [&](Agent &agent) -> std::expected<core::Result, core::Error> {
                if (agent.isRitualInProgress()) {
                    return std::unexpected(core::Error{core::ErrorCode::RITUAL_ALREADY_IN_PROGRESS});
                }

                const auto duration = RitualTimePerLevel * (agent.getLevel() + 1);
                if (!agent.startRitual(duration, std::chrono::steady_clock::now())) {
                    return std::unexpected(core::Error{core::ErrorCode::NOT_ENOUGH_RESOURCES});
                }

                return core::Result{
                    .agentId = agent.getId(),
                    .data = core::Result::Ritual{
                        .result = core::Result::RitualStartResult::STARTED
                    }
                };
            });
    }

    std::expected<core::Result, core::Error> World::look(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::Direction direction
    ) {
        return recordAction(clientId, agentId,  {.type = GameCommand::LOOK},
            [&](Agent &agent) -> std::expected<core::Result, core::Error> {
            const auto &origin = m_matrix.getCell(agent);
            if (!origin) {
                return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});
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

        const auto it = m_agents.find(agentId);

        if (it == m_agents.end()) {
            return std::unexpected(core::Error{core::ErrorCode::AGENT_NOT_FOUND});
        }

        return core::HistorySnapshot{
            .agentId = agentId,
            .now = std::chrono::steady_clock::now(),
            .entries = it->second.getHistory(afterId)
                       | std::views::transform([](const auto &entry) -> core::HistoryEntrySnapshot {
                           return {
                               .id = entry.id,
                               .type = entry.type,
                               .at = entry.at,
                               .position = entry.position,
                               .success = entry.success,
                               .target = entry.target,
                               .resource = entry.resource,
                           };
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

        const auto &agents = m_agents;

        for (auto &cell: m_matrix.getCells()) {
            for (const auto &[index, resource]: cell.getResources()) {
                result.resources.push_back({
                    .position = cell.getPosition(),
                    .subCell = index,
                    .type = resource.type,
                    .expiresAt = resource.expiresAt
                });
            }
        }

        result.agents.append_range(
            agents | std::views::values | std::views::transform([&](const auto &agent) -> core::AgentSnapshot {
                const Cell *cell = m_matrix.getCell(agent);
                const Agent::GivenCounter &counter = agent.getGivenCounter();
                const auto lastAction =  agent.getLastSuccess();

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
        const auto agent = findAgentUnlocked(agentId);
        if (!agent) {
            return std::nullopt;
        }

        return agent->getClientId();
    }

    void World::removeClientAgent(const core::ClientId clientId) {
        std::scoped_lock lock_guard(m_stateMutex);

        std::erase_if(m_agents, [&](auto &entry) {
            auto &agent = entry.second;
            if (agent.getClientId() != clientId) {
                return false;
            }
            m_matrix.removeAgent(agent);
            return true;
        });
    }
}
