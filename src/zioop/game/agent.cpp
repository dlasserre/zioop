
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

    void Agent::attack(Agent &target) {
        m_attackTarget = target.getId();
        ++m_attackCount;
        target.damage(getLevel() * DAMAGE);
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

    void Agent::heal(const std::size_t points) {
        const std::size_t full = BASE_HP + (getLevel() - 1) * HP_PER_LEVEL;
        m_health = std::min<std::size_t>(full, m_health + points);
    }

    bool Agent::damage(const std::size_t damage) {
        if (killed()) {
            return false;
        }
        m_health = std::max(0, static_cast<int>(m_health - damage));
        return true;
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

    Agent::GivenCounter Agent::getGivenCounter() const {
        return m_counter;
    }

    void Agent::give(const core::Type resourceType, const core::AgentId targetId) {
        ++m_counter.counter;
        m_counter.targetId = targetId;
        m_counter.resource = resourceType;
    }



    std::optional<std::string> Agent::getSpeech(const std::chrono::steady_clock::time_point now) const {
        if (!m_speech || now >= m_speech->until) {
            return std::nullopt;
        }
        return m_speech->message;
    }
}
