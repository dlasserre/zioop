#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    struct Healing {
        static constexpr Color WATER{70, 225, 215, 255};

        float age{};
        float height{};
        float radius{};
        Vector3 feet{};
        int seed{};
    };

    [[nodiscard]] std::vector<Healing> FindHealings(const FrameView &view);

    void DrawHealingRibbons(const FrameView &view, const Healing &healing, bool light);

    void DrawHealingGlow(const FrameView &view, const Healing &healing, float night);
}
