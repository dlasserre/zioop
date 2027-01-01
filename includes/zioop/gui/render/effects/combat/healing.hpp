#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    struct Healing {
        static constexpr Color Water{70, 225, 215, 255};

        float age{};
        float height{};
        float radius{};
        Vector3 feet{};
        int seed{};
    };

    [[nodiscard]] std::vector<Healing> findHealings(const FrameView &view);

    void drawHealingRibbons(const FrameView &view, const Healing &healing, bool light);

    void drawHealingGlow(const FrameView &view, const Healing &healing, float night);
}
