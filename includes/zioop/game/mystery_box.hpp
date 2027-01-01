#pragma once

#include "zioop/game/agent.hpp"
#include "zioop/game/resource.hpp"

import std;
import zioop.core.types;

namespace game {
    class MysteryBox {
        using Clock = std::chrono::steady_clock;
        using Resources = std::vector<core::InventoryResource>;

    public:
        explicit MysteryBox(
            const core::BoxId id,
            const core::BoxType type,
            Resources resources,
            const Clock::time_point now
        ) : m_id(id),
            m_boxType(type),
            m_resources(std::move(resources)),
            m_expiresAt(now + LIFETIME) {
        }

        [[nodiscard]] core::BoxId getId() const {
            return m_id;
        }

        [[nodiscard]] const Resources &getResources() const {
            return m_resources;
        }

        [[nodiscard]] bool expired() const {
            return Clock::now() >= m_expiresAt;
        }

        [[nodiscard]] core::BoxType getType() const {
            return m_boxType;
        }

        void open(Agent &agent, Clock::time_point now);

    private:
        static constexpr auto LIFETIME = std::chrono::seconds{120};

        core::BoxId m_id{};
        core::BoxType m_boxType = core::BoxType::COMMON;
        Resources m_resources{};
        Clock::time_point m_expiresAt{};
    };
}
