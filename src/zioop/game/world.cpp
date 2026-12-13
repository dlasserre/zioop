#include <limits>

#include "zioop/game/world.hpp"
#include "zioop/game/matrix.hpp"

import std;
import zioop.core.errors;
import zioop.core.results;
import zioop.core.events;

namespace {

    template<typename T>
    struct is_expected: std::false_type {};

    template<typename T, typename E>
    struct is_expected<std::expected<T, E>> : std::true_type {};

    template<typename T>
    inline constexpr bool is_expected_v = is_expected<std::remove_cvref_t<T>>::value;

    std::optional<core::Direction> directionFrom(const std::int64_t dx, const std::int64_t dy) {
        if (dx == 0 && dy == 0) {
            return std::nullopt;
        }
        if (std::abs(dx) > std::abs(dy)) {
            return dx > 0 ? core::Direction::EAST : core::Direction::WEST;
        }
        return dy > 0 ? core::Direction::SOUTH : core::Direction::NORTH;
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
        const auto it = m_agents.find(clientId);
        return it == m_agents.end()
            ? 0
            : it->second.size();
    }

    std::weak_ptr<Agent> World::findAgentUnlocked(const core::AgentId agentId) {
        const auto it = m_agentIndex.find(agentId);

        if (it == m_agentIndex.end()) {
            return {};
        }

        return it->second.agent;
    }

    void World::removeAgentUnlocked(Agent& agent, RemovalEvent auto event) {
        const auto agentId = agent.getId();
        const auto clientId = agent.getClientId();

        m_matrix.removeAgent(agent);

        emitUnlocked({
            .agentId = agentId,
            .clientId = clientId,
            .data = event
        });

        m_agentIndex.erase(agentId);
        std::erase_if(m_agents.at(clientId), [agentId](const auto& a) {
           return a->getId() ==  agentId;
        });
    }

    std::weak_ptr<Agent> World::findAgentUnlocked(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) const {
        const auto it = m_agentIndex.find(agentId);

        if (it == m_agentIndex.end() || it->second.clientId != clientId) {
            return {};
        }

        return it->second.agent;
        }

    template<typename F>
    auto World::withAgent(const core::ClientId clientId, const core::AgentId agentId, F &&f) {
        using R = std::invoke_result_t<F, Agent &>;

        std::scoped_lock lock(m_stateMutex);

        const auto agent = findAgentUnlocked(clientId, agentId);
        const auto ptr = agent.lock();

        if constexpr (std::is_void_v<R>) {
            if (!ptr) return false;
            std::invoke(std::forward<F>(f), *ptr);
            return true;
        } else if constexpr(is_expected_v<R>) {
            if (!ptr) return R{std::unexpected(core::Error{core::ErrorCode::AGENT_NOT_FOUND})};
            return std::invoke(std::forward<F>(f), *ptr);
        } else {
            if (!ptr) return std::optional<R>{};
            return std::optional<R>{std::invoke(std::forward<F>(f), *ptr)};
        }
    }

    void World::tick(const std::chrono::steady_clock::time_point now) {
        std::scoped_lock lock_guard(m_stateMutex);

        m_matrix.repop(now);

        for (const auto &[clientId, agents]: m_agents) {
            for (const auto &agent: agents) {
                if (agent->completeRitual(now)) {
                    agent->setFullLife();
                    emitUnlocked({
                        .agentId = agent->getId(),
                        .clientId = clientId,
                        .data = core::Event::RitualCompleted{
                            .level = agent->getLevel()
                        }
                    });
                }

                const auto rottedResources = agent->getInventory().update(now);
                if (!rottedResources.empty()) {
                    emitUnlocked({
                        .agentId = agent->getId(),
                        .clientId = clientId,
                        .data = core::Event::DeletedRottenResources{
                            .resources = rottedResources
                        }
                    });
                }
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
        return withAgent(clientId, agentId, [this, &targetId, &type](Agent &agent)
            -> std::expected<core::Result, core::Error> {
            const auto target = findAgentUnlocked(targetId);
            auto targetAgent = target.lock();
            if (!targetAgent) {
                return std::unexpected(core::Error{core::ErrorCode::TARGET_NOT_FOUND});
            }

            if (targetAgent.get() == &agent) {
                return std::unexpected(core::Error{core::ErrorCode::CANT_GIVE_YOURSELF});
            }

            if (agent.getCell() != targetAgent->getCell()) {
                return std::unexpected(core::Error{core::ErrorCode::TARGET_TOO_FAR});
            }

            const auto &result =
                agent.getInventory().give(type, targetAgent->getInventory());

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
        return withAgent(clientId, agentId, [type](Agent &agent)
            -> std::expected<core::Result, core::Error> {
            const auto taken = agent.take(type);

            if (!taken.taken) {
                return std::unexpected(core::Error{core::ErrorCode::CANT_TAKE_RESOURCE, static_cast<int>(type)});
            }

            return core::Result{
                .agentId = agent.getId(),
                .data = taken
            };
        });
    }

    std::optional<core::ClientId> World::findOwnerUnlocked(const core::AgentId agentId) {
        for (const auto &[clientId, agents]: m_agents) {
            for (const auto &agent: agents) {
                if (agent->getId() == agentId) return clientId;
            }
        }
        return std::nullopt;
    }

    std::expected<core::Result, core::Error> World::attack(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::AgentId targetId
    ) {
        return withAgent(clientId, agentId, [this, &targetId](Agent &agent)
            -> std::expected<core::Result, core::Error> {
            const auto target = findAgentUnlocked(targetId);
            const auto targetAgent = target.lock();
            if (!targetAgent) {
                return std::unexpected(core::Error(core::ErrorCode::TARGET_NOT_FOUND));
            }

            const auto result = agent.attack(targetAgent);
            if (!result) {
                return std::unexpected(result.error());
            }

            if (result->status == core::Result::AttackStatus::KILLED) {
                m_matrix.removeAgent(*targetAgent);
                    emitUnlocked({
                        .agentId = targetId,
                        .clientId = targetAgent->getClientId(),
                        .data = core::Event::Died{}
                    });
                    m_agentIndex.erase(targetId);
                    std::erase_if(m_agents.at(targetAgent->getClientId()), [targetId](const auto &a) {
                        return a->getId() == targetId;
                    });
            }
            return core::Result{
                .agentId = agent.getId(),
                .data = *result
            };
        });
    }

    std::optional<World::InitPlacement> World::placeAgent(
        const core::ClientId clientId
    ) {
        auto agent = std::make_shared<Agent>(clientId);
        const auto position = m_matrix.addAgent(*agent);

        if (!position) {
            return std::nullopt;
        }

        const auto &agentId = agent->getId();

        m_agentIndex.emplace(agent->getId(), AgentEntry{
            .clientId = clientId,
            .agent = agent
        });
        m_agents[clientId].push_back(std::move(agent));

        return InitPlacement{
            .agentId = agentId,
            .position = *position,
        };
    }

    std::expected<core::Result, core::Error> World::heal(
        const core::ClientId clientId,
        const core::AgentId agentId
    ) {
        return withAgent(clientId, agentId, [](Agent &agent) -> std::expected<core::Result, core::Error> {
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
        return withAgent(clientId, agentId, [this, &clientId] (Agent &agent)
            -> std::expected<core::Result, core::Error> {
            auto &inventory = agent.getInventory();
            const auto &index = agent.getLevel() - 1;
            auto &cost = requirements[index];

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

    std::expected<core::Result, core::Error> World::initClient(const core::ClientId clientId) {
        std::scoped_lock lock(m_stateMutex);

        if (m_agents.contains(clientId)) {
            return std::unexpected(core::Error{core::ErrorCode::CLIENT_ID_ALREADY_REGISTERED});
        }

        const auto &placement = placeAgent(clientId);
        if (!placement) {
            m_agents.erase(clientId);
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
        return withAgent(clientId, agentId, [&](Agent &speaker) -> std::expected<core::Result, core::Error> {
            const auto cell = speaker.getCell();
            if (!cell) {
                return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});
            }
            const auto [x, y] = cell->getPosition();
            speaker.say(message, std::chrono::steady_clock::now() + SpeechDuration);

            for (const auto &[listenerClientId, agents]: m_agents) {
                for (const auto &listener: agents) {
                    if (listener->getId() == agentId || !listener->getCell()) {
                        continue;
                    }
                    const auto position = listener->getCell()->getPosition();
                    const auto dx = static_cast<long long>(x) - static_cast<long long>(position.x);
                    const auto dy = static_cast<long long>(y) - static_cast<long long>(position.y);

                    if (std::max<std::size_t>(std::abs(dx), std::abs(dy)) > getBroadCastRange(speaker.getLevel())) continue;

                    emitUnlocked({
                        .agentId = listener->getId(),
                        .clientId = listenerClientId,
                        .data = core::Event::Message{
                            .speakerId = agentId,
                            .direction = directionFrom(dx, dy),
                            .message = message
                        }
                    });
                }
            }

            return core::Result{
                .agentId = speaker.getId(),
                .data = {} //@todo make broadcast result.
            };
        });
    }

    std::expected<core::Result, core::Error> World::move(
        const core::ClientId clientId,
        const core::AgentId agentId,
        const core::Direction direction
    ) {
        return withAgent(clientId, agentId,[&](Agent &agent) -> std::expected<core::Result, core::Error> {

            const auto &position = agent.move(m_matrix, direction);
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
        return withAgent(clientId, agentId, [&resources](Agent &agent) -> std::expected<core::Result, core::Error> {
            auto& inventory = agent.getInventory();

            ResourceCount required{};

            for (const auto &[type, quantity]: resources) {
                const auto index = std::to_underlying(type);
                if (index < 0 ||index >= RESOURCE_KIND) {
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

            const auto cell = agent.getCell();
            if (!cell) return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});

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
        return withAgent(clientId, agentId, [&](Agent &agent) -> std::expected<core::Result, core::Error> {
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
        return withAgent(clientId, agentId, [&](Agent &agent) -> std::expected<core::Result, core::Error> {
            const auto result = agent.look(m_matrix, direction);

            if (!result) {
                return std::unexpected(core::Error{core::ErrorCode::NOT_YET_READY});
            }
            if (result) {
                agent.recordLook(direction);
            }
            return core::Result{
                .agentId = agent.getId(),
                .data = *result
            };
        });
    }

    core::MatrixSnapshot World::getMatrix() const {
        std::scoped_lock lock_guard(m_stateMutex);

        const auto now = std::chrono::steady_clock::now();
        core::MatrixSnapshot result{
            .sizeX = m_matrix.getSizeX(),
            .sizeY = m_matrix.getSizeY()
        };

        std::unordered_map<core::AgentId, core::ClientId> owners;
        for (const auto &[clientId, agents]: m_agents) {
            for (const auto &agent: agents) {
                owners.emplace(agent->getId(), clientId);
            }
        }

        for (const auto &cell: m_matrix.getCells()) {
            for (const auto &[subCell, type]: cell.getResources()) {
                result.resources.push_back({
                    .position = cell.getPosition(),
                    .subCell = subCell,
                    .type = type
                });
            }

            for (const auto &agent: cell.getAgents()) {
                if (!agent) continue;
                result.agents.push_back({
                    .agentId = agent->getId(),
                    .teamId = agent->getClientId(),
                    .health = agent->getHealth(),
                    .level = agent->getLevel(),
                    .position = cell.getPosition(),
                    .subCell = cell.getSubCell(*agent).value_or(0),
                    .inventory = agent->getItems(),
                    .message = agent->getSpeech(now),
                    .ritual = agent->isRitualInProgress(),
                    .lookDirection = agent->getLookDirection(),
                    .lookCount = agent->getLookCount(),
                    .attackTarget = agent->getAttackTarget(),
                    .attackCount = agent->getAttackCount()
                });
            }
        }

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
        const auto agent = findAgentUnlocked(agentId).lock();
        if (!agent) {
            return std::nullopt;
        }

        return agent->getClientId();
    }

    void World::removeClientAgent(const core::ClientId clientId) {
        std::scoped_lock lock_guard(m_stateMutex);

        const auto it = m_agents.find(clientId);
        if (it == m_agents.end()) {
            return;
        }

        for (const auto &agent: it->second) {
            m_agentIndex.erase(agent->getId());
            m_matrix.removeAgent(*agent);
        }
        m_agents.erase(it);
    }
}
