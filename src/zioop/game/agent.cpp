
#include "zioop/game/inventory.hpp"
#include "zioop/game/matrix.hpp"
#include "zioop/game/agent.hpp"

import std;

namespace game {


    constexpr std::size_t DAMAGE = 2;

    namespace {
        std::uint64_t nextAgentId = 1;
    }

    Agent::Agent(const core::ClientId clientId)
        : m_clientId(clientId), m_id(core::AgentId{nextAgentId++}) {
    }

    bool Agent::startRitual(
        const std::chrono::seconds duration,
        const std::chrono::steady_clock::time_point now
    ) {
        if (isRitualInProgress() || m_level >= MAX_LEVEL) {
            return false;
        }

        if (
            const auto index = m_level - 1;
            index >= RITUAL_REQUIREMENTS.size() ||
            !m_inventory.remove(RITUAL_REQUIREMENTS[index])
        ) {
            return false;
        }

        m_ritual = Ritual{
            .targetLevel = m_level + 1,
            .finishesAt = now + duration
        };

        return true;
    }

    core::Result::AttackStatus Agent::checkAttack(const Agent* agent) const {
        if (agent->killed()) return StatusAttack::ALREADY_KILLED;
        if (isRitualInProgress() || agent->isRitualInProgress()) return StatusAttack::RITUAL_IN_PROGRESS;
        if (getClientId() == agent->getClientId()) return StatusAttack::SAME_OWNER;
        if (!getCell() || getCell() != agent->getCell()) return StatusAttack::TOO_FAR;
        if (getLevel() < agent->getLevel()) return StatusAttack::TARGET_NOT_FOUND;

        return StatusAttack::DAMAGED;

    }

    std::expected<core::Result::Attack, core::Error> Agent::attack(const std::weak_ptr<Agent> &target) {
        const auto agent = target.lock();
        if (!agent) {
            return std::unexpected(core::Error{core::ErrorCode::AGENT_NOT_FOUND});
        }
        core::Result::Attack result;
        result.targetId = agent->getId(); //@todo need to be refactor to raw pointer.
        result.status = checkAttack(agent.get());
        if (result.status != core::Result::AttackStatus::DAMAGED) {
            return result;
        }
        m_attackTarget = agent->getId();
        ++m_attackCount;
        agent->damage(getLevel() * DAMAGE);
        result.status = agent->killed() ? core::Result::AttackStatus::KILLED : core::Result::AttackStatus::DAMAGED;

        return result;
    }

    bool Agent::completeRitual(const std::chrono::steady_clock::time_point now) {
        if (!m_ritual || now < m_ritual->finishesAt) {
            return false;
        }

        m_level = m_ritual->targetLevel;
        m_ritual.reset();
        return true;
    }

    void Agent::setFullLife() {
        const auto level = std::max(1, static_cast<int>(getLevel()));
        const std::size_t hp = BASE_HP + (level - 1) * HP_PER_LEVEL;
        m_health = hp;
    }

    bool Agent::damage(const std::size_t damage) {
        if (killed()) {
            return false;
        }
        m_health = std::max(0, static_cast<int>(m_health - damage));
        return true;
    }

    void Agent::setCell(Cell *cell) {
        m_cell = cell;
    }

    [[nodiscard]] core::Result::Taken Agent::take(const core::Type type) {
        if (m_cell && !isRitualInProgress()) {
            if (const auto resourceType = m_cell->take(*this, type)) {
                m_inventory.add(*resourceType, Inventory::Clock::now());

                return {.taken = true, .inventory = getItems()};
            }
        }

        return {.taken = false, .inventory = getItems()};
    }

    std::vector<core::InventoryResource> Agent::getItems() const {
        return m_inventory.getItems()
            | std::views::enumerate
            | std::views::filter([](const auto &entry) {return std::get<1>(entry);})
            | std::views::transform([](const auto &entry) {
                const auto &[type, quantity] = entry;
                return core::InventoryResource{
                    .type = static_cast<core::Type>(type),
                    .quantity = quantity
                };
            })
            | std::ranges::to<std::vector>();
    }

    Inventory &Agent::getInventory() {
        return m_inventory;
    }

    std::optional<core::Position> Agent::move(
        Matrix &matrix,
        const core::Direction direction
    ) {
        if (isRitualInProgress()) {
            return std::nullopt;
        }
        return matrix.moveAgent(*this, direction);
    }

    std::optional<core::Result::Look> Agent::look(
        const Matrix &matrix,
        const core::Direction direction
    ) const {
        if (!m_cell) {
            return std::nullopt;
        }

        const auto positions = matrix.getVisiblePositions(
            m_cell->getPosition(),
            direction,
            m_level
        );

        auto result = std::make_optional<core::Result::Look>();

        for (const auto &position: positions) {
            const auto *cell = matrix.getCell(position);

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
                    .type = resource.type
                });
            }

            for (const auto &agent: cell->getAgents()) {
                if (!agent || agent == this) {
                    continue;
                }
                observed.agents.push_back(core::Result::ObservedAgent{
                    .id = agent->getId(),
                    .level = agent->getLevel(),
                    .health = agent->getHealth()
                });
            }

            result->cells.push_back(observed);
        }

        return result;
    }

    std::optional<core::Direction> Agent::getLookDirection() const {
        return m_lookDirection;
    }

    std::size_t Agent::getLookCount() const {
        return m_lookCount;
    }

    std::optional<core::AgentId> Agent::getAttackTarget() const {
        return m_attackTarget;
    }

    std::size_t Agent::getAttackCount() const {
        return m_attackCount;
    }

    core::ClientId Agent::getClientId() const {
        return m_clientId;
    }

    std::chrono::steady_clock::time_point Agent::reserve(
        const std::chrono::milliseconds duration,
        const Clock::time_point now
    ) {
        const auto start = std::max(now, m_readyAt);
        m_readyAt = start + duration;
        return start;
    }

    void Agent::say(std::string message, const std::chrono::steady_clock::time_point until) {
        m_speech = Speech{.message = std::move(message), .until = until};
    }

    void Agent::recordLook(const core::Direction direction) {
        m_lookDirection = direction;
        ++m_lookCount;
    }

    std::optional<std::string> Agent::getSpeech(const std::chrono::steady_clock::time_point now) const {
        if (!m_speech || now >= m_speech->until) {
            return std::nullopt;
        }
        return m_speech->message;
    }
}
