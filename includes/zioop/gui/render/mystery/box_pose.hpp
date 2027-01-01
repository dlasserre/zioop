#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    [[nodiscard]] Matrix BoxTransform(const FrameView &view, const scene::MysteryBox &box);

    [[nodiscard]] Vector3 GroundOf(const Matrix &world);

    void SetBoxPose(const FrameView &view, const scene::MysteryBox &box);

    [[nodiscard]] Vector3 CoreOf(const FrameView &view, const scene::MysteryBox &box, const Matrix &world);

    [[nodiscard]] Vector3 GiftPlace(const FrameView &view, const scene::MysteryBox &box, const Matrix &world, std::size_t gift, float age);
}
