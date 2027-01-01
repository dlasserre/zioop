#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;
import zioop.core.types;

namespace gui::render {
    inline constexpr int Apple = std::to_underlying(core::Type::Apple);
    inline constexpr int Cake = std::to_underlying(core::Type::Cake);
    inline constexpr int Meat = std::to_underlying(core::Type::Meat);
    inline constexpr int MagicWater = std::to_underlying(core::Type::MagicWater);

    inline constexpr float PropScale = 0.1f;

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

    void forEachHarvestPlace(const FrameView &view, const std::function<void(const HarvestPlace &)> &visit);

    [[nodiscard]] float pop(float t);

    [[nodiscard]] Vector3 turnAround(Vector3 local, float angle);

    [[nodiscard]] std::optional<ItemAnchor> anchorOnSpot(const HarvestPlace &place, std::size_t slot, float time);
}
