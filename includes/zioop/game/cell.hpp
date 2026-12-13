#pragma once


#include "zioop/game/resource.hpp"

import std;

namespace game {
    constexpr unsigned int MAX_AGENTS_PER_CELL = 4;
    constexpr int SUBCELL_COUNT = 4;
    constexpr std::chrono::seconds REPOP_TIME(10);

    class Agent;

    struct CellResource {
        std::size_t subCell{};
        core::Type type{};
    };

    class Cell {
    public:
        using Clock = std::chrono::steady_clock;

        explicit Cell();

        [[nodiscard]] bool isFull() const;

        [[nodiscard]] bool empty() const;

        [[nodiscard]] std::size_t countResources() const;

        [[nodiscard]] bool contains(const Agent &agent);

        [[nodiscard]] std::vector<CellResource> getResources() const;

        [[nodiscard]] std::optional<core::Type> take(Agent &agent, core::Type type);

        [[nodiscard]] std::optional<std::size_t> getSubCell(const Agent &agent) const;

        bool emplace(Agent &agent);

        bool remove(const Agent &agent);

        void addResource(core::Type type);

        void addResource(core::Type type, std::size_t quantity);

        void repop(Clock::time_point now);

        [[nodiscard]]
        core::Position getPosition() const {
            return {.x = m_pos.x, .y = m_pos.y};
        }

        [[nodiscard]]
        const std::array<Agent *, MAX_AGENTS_PER_CELL> &getAgents() const {
            return m_agents;
        }

        void setPosition(const core::Position position) {
            this->m_pos = position;
        }

    private:
        struct Item {
            core::Type type{};
            double weight{};
        };

        std::array<Agent *, MAX_AGENTS_PER_CELL> m_agents{};
        core::Position m_pos{};
        std::array<std::vector<core::Type>, SUBCELL_COUNT> m_resources{};
        Clock::time_point m_nextRepop;

        [[nodiscard]] bool hasResources() const;

        void pushResource(core::Type type);
    };
}
