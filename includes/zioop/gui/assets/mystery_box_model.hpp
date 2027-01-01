#pragma once

#include "zioop/gui/assets/model_render.hpp"

import std;

namespace gui::assets {
    struct MysteryBoxModel {
        OwnedModel body;
        std::array<int, 6> clips{};
        int core{-1};
        int gift{-1};
    };

    [[nodiscard]] std::expected<MysteryBoxModel, AssetError> LoadMysteryBox(std::string_view rarity);
}
