#pragma once

#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    struct WeaponLook {
        Color color;
        Color deep;
    };

    struct Impact {
        scene::Weapon weapon{};
        float level{1.0f};
        float age{};
        float height{};
        Vector3 feet{};
        Vector3 heart{};
        Vector3 direction{};
        int seed{};
        std::vector<Vector3> points{};

        [[nodiscard]] float chance(const int k, const unsigned number) const { return world::hash01(seed + k * 31, k, number); }
    };

    [[nodiscard]] WeaponLook lookOf(scene::Weapon weapon);

    [[nodiscard]] std::vector<Impact> findImpacts(const FrameView &view);

    [[nodiscard]] std::pair<Vector3, Vector3> screenAxes(const FrameView &view);
}
