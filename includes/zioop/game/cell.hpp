#pragma once

#include "zioop/game/resource.hpp"
#include "zioop/game/matrix.hpp"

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

        explicit Cell(std::mt19937 &engine);

        Cell(const Cell &) = delete;
        Cell &operator=(const Cell &) = delete;
        Cell(Cell &&) = default;;
        Cell &operator=(Cell &&) = default;;

        [[nodiscard]] bool isFull() const;

        [[nodiscard]] bool empty() const;

        [[nodiscard]] std::size_t countResources() const;

        [[nodiscard]] bool contains(const Agent &agent) const;

        [[nodiscard]] bool contains(const core::Type resourceType) const;

        [[nodiscard]] auto getResources() const {
            return m_resources
                | std::views::enumerate
                | std::views::transform([](const auto& entry) {
                    const auto& [index, pile] = entry;

                    return pile
                        | std::views::transform([index](const Resource& resource) {
                            return std::pair<std::size_t, const Resource&>{
                                static_cast<std::size_t>(index), resource
                            };
                        });
                })
                | std::views::join;
        }

        [[nodiscard]] std::optional<Resource> take(Agent &agent, core::Type type);

        [[nodiscard]] std::optional<std::size_t> getSubCell(const Agent &agent) const;

        bool emplace(Agent &agent);

        bool remove(const Agent &agent);

        void addResource(core::Type type);

        void addResource(core::Type type, std::size_t quantity);

        void repop(Clock::time_point now, std::mt19937 &engine);

        [[nodiscard]]
        core::Position getPosition() const {
            return {.x = m_pos.x, .y = m_pos.y};
        }

        [[nodiscard]]
        auto getAgents() const {
            return m_agents | std::views::filter([](const auto* agent) {
                return agent != nullptr;
            });
        }

        void setPosition(const core::Position position) {
            this->m_pos = position;
        }

    private:
        std::array<Agent *, MAX_AGENTS_PER_CELL> m_agents{};
        core::Position m_pos{};
        std::array<std::vector<Resource>, SUBCELL_COUNT> m_resources{};
        Clock::time_point m_nextRepop;

        [[nodiscard]] bool hasResources() const;

        void pushResource(const core::Type& type, const Clock::time_point& expiresAt = Clock::time_point::max());

        void pushResource(const Resource &resource);
    };
}














