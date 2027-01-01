#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;
import zioop.core.types;

namespace gui::render {
    inline constexpr int APPLE = std::to_underlying(core::Type::APPLE);
    inline constexpr int CAKE = std::to_underlying(core::Type::CAKE);
    inline constexpr int MEAT = std::to_underlying(core::Type::MEAT);
    inline constexpr int MAGIC_WATER = std::to_underlying(core::Type::MAGIC_WATER);

    inline constexpr float PROP_SCALE = 0.1f;

    struct HarvestPlace {
        const scene::HarvestSpot &spot;
        int x;
        int z;
        Vector3 base;
        float angle;
        std::size_t tree;
    };

    struct ItemAnchor {
        Vector3 position;
        bool hanging{false};
    };

    void ForEachHarvestPlace(const FrameView &view, const std::function<void(const HarvestPlace &)> &visit);

    [[nodiscard]] float Pop(float t);

    [[nodiscard]] Vector3 TurnAround(Vector3 local, float angle);

    [[nodiscard]] std::optional<ItemAnchor> AnchorOnSpot(const HarvestPlace &place, std::size_t slot, float time);
}
