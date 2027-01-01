
#include "zioop/game/matrix.hpp"

import std;
import zioop.core.errors;

namespace game {
    Matrix::Matrix(
        const std::size_t sizeX,
        const std::size_t sizeY,
        const std::uint32_t seed
    ):  m_sizeX(sizeX),
        m_sizeY(sizeY),
        m_engine(seed)
    {
        if (sizeX == 0 || sizeY == 0) {
            throw std::invalid_argument(
                "Matrix dimensions must be greater than 0"
            );
        }
        m_cells.reserve(m_sizeX);
        for (std::size_t x = 0; x < m_sizeX; ++x) {
            std::vector<Cell> row;
            row.reserve(m_sizeY);
            for (std::size_t y = 0; y < m_sizeY; ++y) {
                auto &cell = row.emplace_back(m_engine);
                cell.setPosition({
                    .x = x,
                    .y = y
                });
            }
            m_cells.emplace_back(std::move(row));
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

        return !m_cells[position.x][position.y].empty();
    }

    std::vector<Cell *> Matrix::getCells(const std::vector<core::Position> &positions) {
        std::vector<Cell*> cells;
        cells.reserve(positions.size());

        for (auto &position: positions) {
            cells.push_back(getCell(position));
        }

        return cells;
    }

    Cell* Matrix::getCell(const Agent& agent)  {
        auto cells = m_cells | std::views::join;
        const auto it = std::ranges::find_if(cells, [&](const Cell& cell) {
            return std::ranges::any_of(cell.getAgents(), [&](const Agent* other) {
                return other->getId() == agent.getId();
            });
        });

        return it != cells.end() ? &*it : nullptr;
    }

    Cell *Matrix::getCell(const core::Position &position) {
        if (position.x >= m_sizeX || position.y >= m_sizeY) {
            return nullptr;
        }

        return &m_cells[position.x][position.y];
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

        std::vector<core::Position> positions;

        for (std::ptrdiff_t depth = 0; depth < static_cast<std::ptrdiff_t>(level); ++depth) {
            for (std::ptrdiff_t left = -depth; left <= depth; ++left) {
                const Offset offset{
                    .x = forward.x * depth + lateral.x * left,
                    .y = forward.y * depth + lateral.y * left
                };
                if (const auto position = offsetMatrix(origin, offset)) {
                    positions.push_back(*position);
                }
            }
        }

        return positions;
    }

    std::expected<core::Position, core::Error> Matrix::moveAgent(
        Agent &agent,
        core::Direction direction
    ) {
        const Cell *cell = getCell(agent);

        if (!cell || !cell->contains(agent)) {
            return std::unexpected(core::Error{core::ErrorCode::CELL_NOT_FOUND});
        }
        auto [x, y] = cell->getPosition();

        const auto target = getNeighborPosition(cell->getPosition(), direction);
        if (!target) {
            return std::unexpected(core::Error{core::ErrorCode::CELL_OUT_OF_MATRIX});
        }

        Cell &destination = m_cells[target->x][target->y];

        if (&destination == cell) {
            return std::unexpected(core::Error{core::ErrorCode::ALREADY_CURRENT_CELL});
        }

        if (destination.isFull()) {
            return std::unexpected(core::Error{core::ErrorCode::CELL_FULL});
        }

        destination.emplace(agent);
        m_cells[x][y].remove(agent);

        std::cout << std::format(
            "Agent={} from=(x:{}, y:{}) to=(x:{}, y:{}) direction={}",
            std::to_underlying(agent.getId()),
            x, y,
            target->x, target->y,
            static_cast<std::size_t>(direction)
        );

        return *target;
    }

    Cell *Matrix::getFreeCell() {
        Cell *selected = nullptr;
        int freeCount = 0;
        auto &gen = m_engine;

        for (auto &row: m_cells) {
            for (auto &cell: row) {
                if (!cell.isFull()) {
                    ++freeCount;
                    if (std::uniform_int_distribution distrib(1, freeCount); distrib(gen) == 1) {
                        selected = &cell;
                    }
                }
            }
        }

        return selected;
    }

    void Matrix::repop(const Clock::time_point now) {
        for (auto &row: m_cells) {
            for (auto &cell: row) {
                cell.repop(now, m_engine);
            }
        }
    }

    std::size_t Matrix::countMysteryBox() const {
        return static_cast<std::size_t>(
            std::ranges::count_if(m_cells | std::views::join, [](const auto& cell) {
                return cell.getMysteryBox().has_value();
            })
        );
    }

    std::optional<core::Position> Matrix::spawnMysteryBox(
        const core::BoxId id,
        const core::BoxType type,
        const Clock::time_point now
    ) {
        auto &cell = getRandomCell();
        return cell.setMysteryBox(MysteryBox{
            id,
            type,
            {
                {.type = core::Type::APPLE, .quantity = 10},
                {.type = core::Type::CAKE, .quantity = 10},
            },
            now
        });
    }

    std::optional<core::Position> Matrix::updateMysteryBoxes(const Clock::time_point now) {
        if (now < m_nextBoxDraw) {
            return std::nullopt;
        }
        m_nextBoxDraw = now + BOX_DRAW_INTERVAL;

        if (countMysteryBox() >= MAX_MYSTERY_BOX ||
            !std::bernoulli_distribution{BOX_CHANCE}(m_engine)) {
            return std::nullopt;
        }

        return spawnMysteryBox(core::BoxId{m_newBoxId++}, core::BoxType::COMMON, now);
    }

    Cell& Matrix::getRandomCell() {
        const auto index =
            std::uniform_int_distribution<std::size_t>{0, m_sizeX * m_sizeY - 1}(m_engine);
        return m_cells[index / m_sizeY][index % m_sizeY];
    }


    void Matrix::removeAgent(const Agent &agent) {
        const auto &cell = getCell(agent);
        if (!cell) {
            return;
        }
        const auto &[x, y] = cell->getPosition();
        m_cells[x][y].remove(agent);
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
