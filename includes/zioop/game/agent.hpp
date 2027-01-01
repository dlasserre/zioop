#pragma once

#include "zioop/game/inventory.hpp"
#include "zioop/game/resource.hpp"
#include "zioop/game/history.hpp"

import std;
import zioop.core.results;

namespace game {
    using StatusAttack = core::Result::AttackStatus;
    constexpr std::size_t MIN_LEVEL = 1;
    constexpr std::size_t MAX_LEVEL = 5;

    inline constexpr std::array<ResourceCount, 3> RITUAL_REQUIREMENTS{{
            {8,  4,  2, 1},
            {14, 6,  4, 2},
            {22, 9,  6, 3},
        }
    };

    class Cell;
    class Matrix;

    class Agent {
    public:

        using Clock = std::chrono::steady_clock;

        struct GivenCounter {
            std::size_t counter{0};
            core::AgentId targetId{};
            core::Type resource{};
        };

        explicit Agent(core::ClientId clientId);

        [[nodiscard]] bool operator==(const Agent &agent) const noexcept {
            return agent.getId() == m_id;
        }

        [[nodiscard]] core::AgentId getId() const { return m_id; }

        [[nodiscard]] std::size_t getLevel() const { return m_level; }

        [[nodiscard]] bool isRitualInProgress() const { return m_ritual.has_value(); }

        [[nodiscard]] bool startRitual(
            std::chrono::seconds duration,
            std::chrono::steady_clock::time_point now
        );

        [[nodiscard]] bool completeRitual(std::chrono::steady_clock::time_point now);

        [[nodiscard]] Inventory &getInventory();

        [[nodiscard]] std::vector<core::InventoryResource> getItems() const;

        void attack(Agent &target);

        [[nodiscard]] bool killed() const { return m_health == 0; }

        [[nodiscard]] std::size_t getHealth() const { return m_health; }

        [[nodiscard]] std::optional<std::string> getSpeech(std::chrono::steady_clock::time_point now) const;

        [[nodiscard]] std::optional<core::Direction> getLookDirection() const;

        [[nodiscard]] std::size_t getLookCount() const;

        [[nodiscard]] std::optional<core::AgentId> getAttackTarget() const;

        [[nodiscard]] std::size_t getAttackCount() const;

        [[nodiscard]] core::ClientId getClientId() const;

        [[nodiscard]] Clock::time_point reserve(
            std::chrono::milliseconds duration,
            Clock::time_point now
        );

        [[nodiscard]] GivenCounter getGivenCounter() const;

        void addHistoryEntry(const History::Entry& entry) {
            m_history.addEntry(entry);
        }

        [[nodiscard]] std::vector<History::Entry> getHistory(const std::size_t id) const {
            return m_history.getEntries(id);
        }

        [[nodiscard]] std::optional<History::Entry> getLastSuccess() const {
            return m_history.getLastSuccess();
        }

        bool damage(std::size_t damage);

        void say(std::string message, std::chrono::steady_clock::time_point until);

        void recordLook(core::Direction direction);

        void give(core::Type resourceType, core::AgentId targetId);

        void setFullLife();

        void heal(std::size_t points);

    private:

        static constexpr std::size_t BASE_HP = 100;
        static constexpr std::size_t HP_PER_LEVEL = 25;

        struct LevelResources {
            int level{};
            std::unordered_map<core::Type, std::size_t> resources{};
        };

        struct Speech {
            std::string message;
            std::chrono::steady_clock::time_point until;
        };

        struct Ritual {
            std::size_t targetLevel;
            std::chrono::steady_clock::time_point finishesAt;
        };

        std::optional<core::AgentId> m_attackTarget;
        std::size_t m_attackCount{0};
        std::size_t m_lookCount{0};
        std::optional<core::Direction> m_lookDirection;
        std::optional<Speech> m_speech;
        Clock::time_point m_readyAt{};
        GivenCounter m_counter{};

        core::ClientId m_clientId;
        core::AgentId m_id{};

        std::size_t m_level{MIN_LEVEL};
        std::size_t m_health{BASE_HP};
        std::optional<Ritual> m_ritual;
        Inventory m_inventory;
        History m_history;
    };
}
