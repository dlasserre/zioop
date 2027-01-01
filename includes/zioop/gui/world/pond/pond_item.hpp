#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    enum class PondItem : std::size_t {
        Cliff, Wreck, Chest, PadLarge, PadMedium, PadSmall, LotusPink, LotusWhite, LotusBud, ReedA, ReedB, ReedC, KoiA, KoiB, KoiC, KoiD, Count
    };

    [[nodiscard]] constexpr PondItem variantOf(const PondItem first, const int offset) {
        return static_cast<PondItem>(static_cast<int>(first) + offset);
    }

    struct PlacedPondItem {
        PondItem item;
        Vector3 position;
        float scale;
        float angle;
        float phase;

        [[nodiscard]] Matrix transform() const;
    };
}
