
#include "zioop/game/cell.hpp"
#include "zioop/game/agent.hpp"

import std;

namespace game {

    namespace {

        core::Type getRandomResource() {
            struct Item {
                core::Type type{};
                double weight{};
            };

            static const std::vector<Item> resources = {
                {.type = core::Type::APPLE, .weight = 50.0f},
                {.type = core::Type::MAGIC_WATER, .weight = 20.0f},
                {.type = core::Type::CAKE, .weight = 20.0f},
                {.type = core::Type::MEAT, .weight = 10.0f},
            };

            static std::discrete_distribution<size_t> dist = [] {
                auto weights = resources | std::views::transform(&Item::weight);
                return std::discrete_distribution<size_t>(weights.begin(), weights.end());
            }();

            static std::mt19937 gen(std::random_device{}());

            return resources[dist(gen)].type;
        }
    }

    Cell::Cell() {
        for (int i = 0; i < SUBCELL_COUNT; ++i) {
            addResource(getRandomResource());
            m_nextRepop = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
        }
    }

    std::size_t Cell::countResources() const {
        std::size_t count = 0;
        for (const auto &resources: m_resources) {
            count += static_cast<int>(resources.size());
        }
        return count;
    }

    bool Cell::hasResources() const {
        return std::ranges::any_of(m_resources, [](const auto& pile) {
            return !pile.empty();
        });
    }

    void Cell::pushResource(const core::Type type) {
        const auto pile = std::ranges::min_element(m_resources, {}, [](const auto& resources) {
            return resources.size();
        });
        pile->push_back(type);
    }

    std::optional<std::size_t> Cell::getSubCell(const Agent &agent) const {
        for (std::size_t subCell = 0; subCell < m_agents.size(); ++subCell) {
            if (m_agents[subCell] == &agent) {
                return subCell;
            }
        }

        return std::nullopt;
    }

    void Cell::addResource(const core::Type type) {
        pushResource(type);
    }

    void Cell::addResource(const core::Type type, const std::size_t quantity) {
        if (quantity == 0) {
            return;
        }
        for (std::size_t i = 0; i < quantity; ++i) {
            addResource(type);
        }
    }

    bool Cell::emplace(Agent &agent) {
        for (Agent *&_agent: m_agents) {
            if (_agent == nullptr) {
                agent.setCell(this);
                _agent = &agent;
                return true;
            }
        }

        return false;
    }

    bool Cell::isFull() const {
        return std::ranges::all_of(m_agents, [](const Agent *agent) {
            return agent != nullptr;
        });
    }

    bool Cell::empty() const {
        return std::ranges::all_of(m_agents, [](const Agent *agent) {
            return agent == nullptr;
        });
    }

    bool Cell::contains(const Agent &agent) {
        return std::ranges::any_of(m_agents, [&agent](Agent *&_agent) {
            return &agent == _agent;
        });
    }

    bool Cell::remove(const Agent &agent) {
        for (Agent *&_agent: m_agents) {
            if (_agent == &agent) {
                _agent = nullptr;
                return true;
            }
        }

        return false;
    }

    void Cell::repop(const Clock::time_point now) {
        if (now >= m_nextRepop && countResources() < SUBCELL_COUNT) {
            pushResource(getRandomResource());
            m_nextRepop = now + REPOP_TIME;
        }
    }

    std::optional<core::Type> Cell::take(Agent& agent, core::Type type) {
        const auto current = getSubCell(agent);
        if (!current) {
            return std::nullopt;
        }

        for (std::size_t step = 0; step < MAX_AGENTS_PER_CELL; ++step) {
            const auto target = *current ^ step;
            if (m_agents[target] != nullptr && m_agents[target] != &agent) {
                continue;
            }
            auto &pile = m_resources[target];
            const auto it = std::ranges::find(pile, type);
            if (it == pile.end()) {
                continue;
            }
            m_agents[*current] = nullptr;
            m_agents[target] = &agent;

            const auto taken = *it;
            pile.erase(it);
            m_nextRepop = Clock::now() + REPOP_TIME;

            return taken;
        }

        return std::nullopt;
    }

    std::vector<CellResource> Cell::getResources() const {
        std::vector<CellResource> result;

        for (std::size_t subCell = 0; subCell < m_resources.size(); ++subCell) {
            for (const auto &resourceType: m_resources[subCell]) {
                result.push_back({
                    .subCell = subCell,
                    .type = resourceType
                });
            }
        }
        return result;
    }

}
