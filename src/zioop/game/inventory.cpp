
#include "zioop/game/inventory.hpp"
#include "zioop/game/world.hpp"

import std;

namespace game {

    void Inventory::add(const core::Type resourceType, const Clock::time_point now) {
        const auto resource = Resource{
            .type = resourceType,
            .expiresAt = now + lifetimes[std::to_underlying(resourceType)]
        };

        m_resources.push_back(resource);
    }

    std::size_t Inventory::count(core::Type type) const {
        return std::ranges::count_if(m_resources, [&](const auto& r) {
            return r.type == type;
        });
    }

    bool Inventory::remove(const ResourceCount &required) {
        if (!hasAll(required)) {
            return false;
        }

        auto left = required;
        std::erase_if(m_resources, [&](const auto& resource) {
            auto &remaining = left[static_cast<std::size_t>(resource.type)];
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
            if (left == 0 || type != r.type) return false;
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

    ResourceCount Inventory::getItems() const {
        ResourceCount items{};

        for (const auto&[type, expiresAt] : m_resources) {
            ++items[std::to_underlying(type)];
        }

        return items;
    }

    bool Inventory::hasAll(const ResourceCount &required) const {
        return std::ranges::all_of(
            std::views::iota(std::size_t{0}, std::size_t{RESOURCE_KIND}),
            [&required, this](std::size_t type) {
                return count(static_cast<core::Type>(type)) >= required[type];
            }
        );
    }

    std::vector<core::Type> Inventory::update(const Clock::time_point now) {
        std::vector<core::Type> rotted;

        std::erase_if(m_resources, [&](auto& r) {
            if (!r.isRotten(now))
                return false;
            rotted.push_back(r.type);
            return true;
        });

        return rotted;
    }

    void Inventory::received(const Resource resource) {
        m_resources.push_back(resource);
    }

    core::Result::GiveStatus Inventory::give(core::Type type, Inventory &target) {
        const auto it = std::ranges::find_if(m_resources, [&](const auto& r) {
            return r.type == type;
        });

        if (it == m_resources.end()) {
            return core::Result::GiveStatus::RESOURCE_NOT_FOUND;
        }

        const auto &resource = *it;

        target.received(resource);
        m_resources.erase(it);
        return core::Result::GiveStatus::GIVEN;
    }

}
