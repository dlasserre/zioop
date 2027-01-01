#pragma once

#include "zioop/game/cell.hpp"
#include "zioop/game/agent.hpp"

import std;
import zioop.core.types;

namespace game {
    enum ANGLE {
        TOP_LEFT = 0,
        TOP_RIGHT,
        BOTTOM_LEFT,
        BOTTOM_RIGHT
    };

    struct Offset {
        std::ptrdiff_t x;
        std::ptrdiff_t y;
    };

    constexpr Offset getOffset(const core::Direction direction) {
        switch (direction) {
            case core::Direction::NORTH: return {.x = 0, .y = -1};
            case core::Direction::SOUTH: return {.x = 0, .y = 1};
            case core::Direction::EAST: return {.x = 1, .y = 0};
            case core::Direction::WEST: return {.x = -1, .y = 0};
        }
        return {.x = 0, .y = 0};
    }

    class Matrix {
    public:
        using Clock = std::chrono::steady_clock;

        explicit Matrix(
            std::size_t sizeX,
            std::size_t sizeY,
            std::uint32_t seed
        );

        std::optional<core::Position> addAgent(Agent &agent);

        void removeAgent(const Agent &agent);

        [[nodiscard]]
        std::optional<core::Position> getNeighborPosition(
            core::Position target,
            core::Direction direction
        ) const;

        [[nodiscard]] std::vector<core::Position> getVisiblePositions(
            core::Position origin,
            core::Direction direction,
            std::size_t level
        ) const;

        [[nodiscard]]
        Cell* getCell(const core::Position &position);

        [[nodiscard]]
        Cell* getCell(const Agent &agent);

        [[nodiscard]]
        std::vector<Cell *> getCells(const std::vector<core::Position> &positions);

        [[nodiscard]]
        Cell* getFreeCell();

        std::expected<core::Position, core::Error> moveAgent(Agent &agent, core::Direction direction);

        [[nodiscard]]
        bool caseIsFull(const core::Position &position) const;

        [[nodiscard]]
        const std::vector<std::vector<Cell>> &getMatrix() const {
            return m_cells;
        }

        [[nodiscard]]
        std::size_t getSizeX() const {
            return m_sizeX;
        }

        [[nodiscard]]
        std::size_t getSizeY() const {
            return m_sizeY;
        }

        [[nodiscard]]
        std::optional<core::Position> offsetMatrix(
            core::Position origin,
            Offset offset
        ) const;

        void repop(Clock::time_point now);

        std::optional<core::Position> updateMysteryBoxes(Clock::time_point now);

        [[nodiscard]] Cell& getRandomCell();

        [[nodiscard]] std::size_t countMysteryBox() const;

        std::optional<core::Position> spawnMysteryBox(core::BoxId id, core::BoxType type, Clock::time_point now);

        [[nodiscard]] auto getCells() const {
            return m_cells
                | std::views::join
                | std::views::transform([](const Cell &cell) -> const Cell & {return cell;}
                );
        }

    private:
        static constexpr int MAX_MYSTERY_BOX{5};
        static constexpr std::chrono::seconds BOX_DRAW_INTERVAL{10};
        static constexpr double BOX_CHANCE{0.10f};

        std::uint64_t m_newBoxId{1};

        std::size_t m_sizeX;
        std::size_t m_sizeY;
        std::vector<std::vector<Cell>> m_cells;
        std::mt19937 m_engine;
        Clock::time_point m_nextBoxDraw{};
    };
}






































