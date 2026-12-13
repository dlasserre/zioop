#pragma once

#include "zioop/game/resource.hpp"

import zioop.core.errors;
import zioop.core.results;
import std;

namespace game {

    class Inventory {
    public:
        using Clock = std::chrono::steady_clock;

        struct Item {
            std::size_t count{0};
        };

        void add(core::Type resourceType, Clock::time_point now);

        bool remove(core::Type type, std::size_t quantity);

        bool remove(const ResourceCount &required);

        void received(Resource resource);

        [[nodiscard]] core::Result::GiveStatus give(core::Type type, Inventory &target);

        [[nodiscard]] std::vector<core::Type> update(Clock::time_point now);

        [[nodiscard]] std::size_t count(core::Type type) const;

        [[nodiscard]] bool hasAll(const ResourceCount &required) const;

        [[nodiscard]] bool has(core::Type type, std::size_t quantity) const;

        [[nodiscard]] bool has(core::Type type) const;

        [[nodiscard]] ResourceCount getItems() const;

    private:
        std::vector<Resource> m_resources;
    };
}
