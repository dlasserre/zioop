#pragma once

#include "zioop/game/resource.hpp"

import zioop.core.results;
import std;

namespace game {

    class Inventory {
    public:
        using Clock = std::chrono::steady_clock;

        struct Item {
            std::size_t count{0};
        };

        void add(std::unique_ptr<Resource> resource, Clock::time_point now);

        bool remove(core::Type type, std::size_t quantity);

        bool remove(const Resource::ResourceCount &required);

        void received(std::unique_ptr<Resource> resource);

        [[nodiscard]] core::Result::GiveStatus give(core::Type type, Inventory &target);

        [[nodiscard]] std::vector<core::Type> update(Clock::time_point now);

        [[nodiscard]] std::size_t count(core::Type type) const;

        [[nodiscard]] bool hasAll(const Resource::ResourceCount &required) const;

        [[nodiscard]] bool has(core::Type type, std::size_t quantity) const;

        [[nodiscard]] bool has(core::Type type) const;

        [[nodiscard]] Resource::ResourceCount getItems() const;

    private:
        std::vector<std::unique_ptr<Resource>> m_resources;
    };
}
