
#include "zioop/game/cell.hpp"
#include "zioop/game/agent.hpp"

import std;

namespace game {

    namespace {

        core::Type getRandomResource(std::mt19937 &engine) {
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

            return resources[dist(engine)].type;
        }
    }

    Cell::Cell(std::mt19937 &engine) {
        for (int i = 0; i < SUBCELL_COUNT; ++i) {
            addResource(getRandomResource(engine));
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

    void Cell::pushResource(const Resource &resource) {
        const auto pile =
            std::ranges::min_element(m_resources, {}, [](const auto &r) {
                return r.size();
            });
        pile->emplace_back(resource);
    }

    void Cell::pushResource(const core::Type& type, const Clock::time_point& expiresAt) {
        const auto pile = std::ranges::min_element(
            m_resources, {}, std::ranges::size);
        pile->push_back({
            .type = type,
            .expiresAt = expiresAt,
        });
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

    void Cell::addResource(
        const core::Type type,
        const std::size_t quantity
    ) {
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

    bool Cell::contains(const Agent &agent) const {
        return std::ranges::contains(m_agents, &agent);
    }

    bool Cell::contains(const core::Type resourceType) const {
        return std::ranges::contains(
            m_resources | std::views::join,
            resourceType,
            &Resource::type
        );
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

    std::optional<core::Position> Cell::setMysteryBox(MysteryBox box) {
        if (m_mystery) {
            return std::nullopt;
        }
        m_mystery = std::move(box);
        return m_pos;
    }

    std::optional<MysteryBox> Cell::takeMysteryBox() {
        return std::exchange(m_mystery, std::nullopt);
    }

    void Cell::repop(const Clock::time_point now, std::mt19937 &engine) {

        if (m_mystery && m_mystery->expired()) {
            m_mystery.reset();
        }

        if (now >= m_nextRepop && countResources() < SUBCELL_COUNT) {
            pushResource(getRandomResource(engine));
            m_nextRepop = now + REPOP_TIME;
        }
    }

    std::optional<Resource> Cell::take(Agent& agent, const core::Type type) {
        const auto current = getSubCell(agent);
        if (!current) {
            return std::nullopt;
        }

        const auto now = Clock::now();

        std::optional<std::size_t> bestTarget;
        std::vector<Resource>::iterator bestIt{};

        for (std::size_t step = 0; step < SUBCELL_COUNT; ++step) {
            const auto target = *current ^ step;

            if (m_agents[target] != nullptr && m_agents[target] != &agent) {
                continue;
            }

            auto& pile = m_resources[target];

            auto resources = pile | std::views::filter([type, now](const auto& resource) {
                    return resource.type == type && !resource.isRotten(now);
                }
            );

            const auto it = std::ranges::min_element(
                resources, {}, &Resource::expiresAt
            );

            if (it == resources.end()) {
                continue;
            }

            if (!bestTarget || it->expiresAt < bestIt->expiresAt) {
                bestTarget = target;
                bestIt = it.base();
            }
        }

        if (!bestTarget) {
            return std::nullopt;
        }

        auto taken = std::move(*bestIt);
        m_resources[*bestTarget].erase(bestIt);

        m_agents[*current] = nullptr;
        m_agents[*bestTarget] = &agent;

        m_nextRepop = now + REPOP_TIME;

        return taken;
    }

}
