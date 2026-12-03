
#include "zioop/game/inventory.hpp"
#include "zioop/game/world.hpp"

import std;

namespace game {

    void Inventory::add(std::unique_ptr<Resource> resource, const Clock::time_point now) {
        resource->startRotting(now);
        m_resources.push_back(std::move(resource));
    }

    std::size_t Inventory::count(core::Type type) const {
        return std::ranges::count_if(m_resources, [&](const auto& r) {
            return r->type() == type;
        });
    }

    bool Inventory::remove(const Resource::ResourceCount &required) {
        if (!hasAll(required)) {
            return false;
        }

        auto left = required;
        std::erase_if(m_resources, [&](const auto& resource) {
            auto &remaining = left[static_cast<std::size_t>(resource->type())];
            if (remaining == 0) {
                return false;
            }
            --remaining;
            return true;
        });
        return true;
    }

    bool Inventory::remove(const core::Type type, const std::size_t quantity) {
        if (count(type) < quantity) {
            return false;
        }

        std::size_t left = quantity;
        std::erase_if(m_resources, [&](const auto &r) {
            if (left == 0 || type != r->type()) return false;
            --left;
            return true;
        });

        return true;
    }

    bool Inventory::has(const core::Type type, const std::size_t quantity) const {
        return count(type) >= quantity;
    }

    bool Inventory::has(const core::Type type) const {
        return has(type, 1);
    }

    Resource::ResourceCount Inventory::getItems() const {
        Resource::ResourceCount items;

        for (const auto& r : m_resources) {
            ++items[std::to_underlying(r->type())];
        }

        return items;
    }

    bool Inventory::hasAll(const Resource::ResourceCount &required) const {
        for (std::size_t type = 0; type < RESOURCE_KIND; type++) {
            if (count(static_cast<core::Type>(type)) < required[type]) {
                return false;
            }
        }

        return true;
    }

    std::vector<core::Type> Inventory::update(const Clock::time_point now) {
        std::vector<core::Type> rotted;

        std::erase_if(m_resources, [&](auto& r) {
            if (!r->isRotten(now))
                return false;
            rotted.push_back(r->type());
            return true;
        });

        return rotted;
    }

    void Inventory::received(std::unique_ptr<Resource> resource) {
        m_resources.push_back(std::move(resource));
    }

    core::Result::GiveStatus Inventory::give(core::Type type, Inventory &target) {
        const auto it = std::ranges::find_if(m_resources, [&](const auto& r) {
            return r->type() == type;
        });

        if (it == m_resources.end()) {
            return core::Result::GiveStatus::RESOURCE_NOT_FOUND;
        }

        target.received(std::move(*it));
        m_resources.erase(it);
        return core::Result::GiveStatus::GIVEN;
    }

}
