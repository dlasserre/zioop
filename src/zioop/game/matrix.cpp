
#include "zioop/game/matrix.hpp"

import std;

namespace game {

    inline std::mt19937 getEngine() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        return gen;
    }

    Matrix::Matrix(
        const std::size_t sizeX,
        const std::size_t sizeY
    ):  m_sizeX(sizeX),
        m_sizeY(sizeY),
        angles{
        {
          {.x = 0, .y = 0},
          {.x = sizeX - 1, .y = 0},
          {.x = 0, .y = sizeY - 1},
          {.x = sizeX - 1, .y = sizeY - 1}
            }
        }
    {
        if (sizeX == 0 || sizeY == 0) {
            throw std::invalid_argument(
                "Matrix dimensions must be greater than 0"
            );
        }
        m_cells.reserve(m_sizeX);
        for (std::size_t x = 0; x < m_sizeX; ++x) {
            std::vector<std::unique_ptr<Cell>> row;
            row.reserve(m_sizeY);
            for (std::size_t y = 0; y < m_sizeY; ++y) {
                auto cell = std::make_unique<Cell>();
                cell->setPosition({
                    .x = x,
                    .y = y
                });
                row.push_back(std::move(cell));
            }
            m_cells.push_back(std::move(row));
        }
    }

    bool Matrix::caseIsFull(
        const core::Position &position
    ) const {
        if (
            position.x >= m_sizeX ||
            position.y >= m_sizeY
        ) {
            throw std::out_of_range(
                "Position outside matrix"
            );
        }

        return !m_cells[position.x][position.y]->empty();
    }

    const Cell *Matrix::getCell(const core::Position &position) const {
        if (position.x >= m_sizeX || position.y >= m_sizeY) {
            return nullptr;
        }

        return m_cells[position.x][position.y].get();
    }

    std::optional<core::Position> Matrix::offsetMatrix(
        core::Position origin,
        const Offset offset
    ) const {
        const auto x = static_cast<std::ptrdiff_t>(origin.x) + offset.x;
        const auto y = static_cast<std::ptrdiff_t>(origin.y) + offset.y;

        if (
            x < 0 || x >= static_cast<std::ptrdiff_t>(m_sizeX) ||
            y < 0 || y >= static_cast<std::ptrdiff_t>(m_sizeY)
        ) {
            return std::nullopt;
        }
        origin.x = static_cast<std::size_t>(x);
        origin.y = static_cast<std::size_t>(y);

        return origin;
    }

    std::optional<core::Position> Matrix::getNeighborPosition(
        const core::Position target,
        const core::Direction direction
    ) const {
        if (m_sizeX == 0 || m_sizeY == 0 ||
            target.x >= m_sizeX || target.y >= m_sizeY) {
            return std::nullopt;
        }
        const Offset offset = getOffset(direction);

        if (offset.x == 0 && offset.y == 0) {
            return std::nullopt;
        }

        return offsetMatrix(
            target,
            offset
        );
    }

    std::vector<core::Position> Matrix::getVisiblePositions(
        const core::Position origin,
        const core::Direction direction,
        const std::size_t level
    ) const {
        core::Direction right;

        switch (direction) {
            case core::Direction::NORTH:
                right = core::Direction::EAST;
                break;
            case core::Direction::SOUTH:
                right = core::Direction::WEST;
                break;
            case core::Direction::EAST:
                right = core::Direction::SOUTH;
                break;
            case core::Direction::WEST:
                right = core::Direction::NORTH;
                break;
            default:
                return {};
        }

        if (level <= 0 || origin.x >= m_sizeX || origin.y >= m_sizeY) {
            return {};
        }

        const Offset forward = getOffset(direction);
        const Offset lateral = getOffset(right);

        std::vector<core::Position> visible;

        /**
        * depth 2 :   (3,3) (4,3) (5,3) (6,3) (7,3)      left = -2 … +2
        * depth 1 :         (4,4) (5,4) (6,4)            left = -1 … +1
        * depth 0 :               (5,5)                  left = 0   ← l'alien
        **/
        for (std::ptrdiff_t depth = 0; depth < static_cast<std::ptrdiff_t>(level); ++depth) {
            for (std::ptrdiff_t left = -depth; left <= depth; ++left) {
                const Offset offset{
                    .x = forward.x * depth + lateral.x * left,
                    .y = forward.y * depth + lateral.y * left
                };
                if (const auto position = offsetMatrix(origin, offset)) {
                    visible.push_back(*position);
                }
            }
        }

        return visible;
    }

    std::optional<core::Position> Matrix::moveAgent(
        Agent &agent,
        core::Direction direction
    ) {
        Cell *cell = agent.getCell();

        if (!cell || !cell->contains(agent)) {
            return std::nullopt;
        }
        auto [x, y] = cell->getPosition();

        const auto target = getNeighborPosition(cell->getPosition(), direction);
        if (!target) {
            return std::nullopt;
        }

        Cell &destination = *m_cells[target->x][target->y];

        if (&destination == cell) {
            return target;
        }

        if (destination.isFull()) {
            return std::nullopt;
        }

        Cell &source = *m_cells[x][y];

        destination.emplace(agent);
        source.remove(agent);
        agent.setCell(&destination);

        std::cout << std::format(
            "Agent={} from=(x:{}, y:{}) to=(x:{}, y:{}) direction={}",
            static_cast<std::size_t>(agent.getId()),
            x, y,
            target->x, target->y,
            static_cast<std::size_t>(direction)
        );

        return target;
    }

    Cell *Matrix::getFreeCell() const {
        Cell *selected = nullptr;
        int freeCount = 0;
        auto gen = getEngine();

        for (const auto &row: m_cells) {
            for (const auto &cell: row) {
                if (!cell->isFull()) {
                    ++freeCount;
                    std::uniform_int_distribution distrib(1, freeCount);
                    if (distrib(gen) == 1) {
                        selected = cell.get();
                    }
                }
            }
        }

        return selected;
    }

    void Matrix::repop(const Clock::time_point now) {
        for (const auto &row: m_cells) {
            for (const auto &cell: row) {
                cell->repop(now);
            }
        }
    }

    void Matrix::removeAgent(Agent &agent) {
        if (const Cell *cell = agent.getCell()) {
            const auto &[x, y] = cell->getPosition();
            Cell &source = *m_cells[x][y];
            source.remove(agent);
        }
        agent.setCell(nullptr);
    }

    std::optional<core::Position> Matrix::addAgent(
        Agent &agent
    ) {
        const auto cell = getFreeCell();
        if (!cell) {
            return std::nullopt;
        }
        cell->emplace(agent);

        return cell->getPosition();
    }
}
