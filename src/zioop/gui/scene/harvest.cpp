#include "zioop/gui/scene/harvest.hpp"

import std;
import zioop.core.types;


namespace gui::scene {
    namespace {
        // On a tie the rare resources win, otherwise the arena would be an orchard.
        constexpr std::array<int, HarvestSpot::Types> ByRarity{
            std::to_underlying(core::Type::MEAT), std::to_underlying(core::Type::MAGIC_WATER),
            std::to_underlying(core::Type::CAKE), std::to_underlying(core::Type::APPLE)
        };

        // The kind that suits the cell best. A spot changes only for a good reason.
        int chooseKind(const int current, const std::array<std::size_t, HarvestSpot::Types> &counts) {
            const int best = *std::ranges::max_element(ByRarity, {}, [&](const int type) { return counts[type]; });
            if (counts[best] == 0) {
                return current; // Nothing left: the empty spot waits for the next one.
            }
            if (current < 0 || counts[current] == 0 || counts[best] >= counts[current] + 2) {
                return best;
            }
            return current;
        }

        void add(std::vector<HarvestItem> &items, const std::size_t missing, const float age) {
            for (std::size_t i = 0; i < missing; ++i) {
                const auto free = std::ranges::find_if_not(items, &HarvestItem::visible);
                auto &item = free != items.end() ? *free : items.emplace_back();
                item = {.present = true, .age = age};
            }
        }

        void remove(std::vector<HarvestItem> &items, const std::size_t extra, const std::span<const std::size_t> takers) {
            std::size_t removed = 0;
            for (auto &item: items | std::views::reverse) {
                if (removed == extra) {
                    break;
                }
                if (item.present) {
                    item.present = false;
                    item.leaving = 0.0f;
                    if (!takers.empty()) {
                        item.taker = takers[removed % takers.size()];
                    }
                    ++removed;
                }
            }
        }
    }

    std::size_t HarvestSpot::count(const int type) const {
        return static_cast<std::size_t>(std::ranges::count_if(items[type], &HarvestItem::present));
    }

    void Harvest::apply(const MatrixSnapshot &previous, const MatrixSnapshot &next) {
        const bool fresh = m_width != next.width || m_height != next.height;
        if (fresh) {
            m_width = next.width;
            m_height = next.height;
            m_spots.assign(m_width * m_height, {});
        }

        std::vector<std::array<std::size_t, HarvestSpot::Types>> counts(m_spots.size());
        for (const auto &resource: next.resources) {
            const auto x = static_cast<std::size_t>(std::max(0l, std::lround(resource.position.x / zioop::CELL_SIZE)));
            const auto y = static_cast<std::size_t>(std::max(0l, std::lround(resource.position.z / zioop::CELL_SIZE)));
            const auto type = static_cast<std::size_t>(resource.type);
            if (x < m_width && y < m_height && type < HarvestSpot::Types) {
                ++counts[y * m_width + x][type];
            }
        }

        // The monsters that have just taken something, cell by cell.
        std::unordered_map<std::size_t, std::vector<std::size_t>> takers;
        for (const auto &[id, agent]: next.agents) {
            const auto before = previous.agents.find(id);
            if (agent.action == "TAKE" && before != previous.agents.end()
                && before->second.actionCount != agent.actionCount) {
                takers[agent.y * m_width + agent.x].push_back(id);
            }
        }

        for (std::size_t cell = 0; cell < m_spots.size(); ++cell) {
            auto &spot = m_spots[cell];
            const auto here = takers.find(cell);
            const std::span<const std::size_t> hands = here != takers.end()
                                                           ? std::span<const std::size_t>(here->second)
                                                           : std::span<const std::size_t>();
            bool grown = false;
            for (std::size_t type = 0; type < HarvestSpot::Types; ++type) {
                const std::size_t shown = spot.count(static_cast<int>(type));
                const std::size_t wanted = counts[cell][type];
                if (wanted > shown) {
                    add(spot.items[type], wanted - shown, fresh ? HarvestItem::GrowTime : 0.0f);
                    grown = true;
                } else if (shown > wanted) {
                    remove(spot.items[type], shown - wanted, hands);
                }
            }
            // Picking never changes the furniture: an empty apple tree stays an apple tree.
            if (grown) {
                spot.wantedKind = chooseKind(spot.wantedKind, counts[cell]);
            }
            if (fresh) {
                spot.kind = spot.wantedKind;
            }
        }
    }

    void Harvest::update(const float deltaTime) {
        for (auto &spot: m_spots) {
            // A spot sinks into the ground before another kind comes out.
            if (spot.kind != spot.wantedKind) {
                spot.growth = spot.kind < 0 ? 0.0f : std::max(0.0f, spot.growth - deltaTime * 2.0f);
                if (spot.growth <= 0.0f) {
                    spot.kind = spot.wantedKind;
                }
            } else {
                spot.growth = std::min(1.0f, spot.growth + deltaTime * 1.2f);
            }

            for (auto &items: spot.items) {
                for (auto &item: items) {
                    item.age += deltaTime;
                    if (item.leaving >= 0.0f) {
                        item.leaving += deltaTime;
                        if (item.leaving >= HarvestItem::LeaveTime) {
                            item = {};
                        }
                    }
                }
            }
        }
    }
}
