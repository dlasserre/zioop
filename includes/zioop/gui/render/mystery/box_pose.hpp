#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    [[nodiscard]] Matrix boxTransform(const FrameView &view, const scene::MysteryBox &box);

    [[nodiscard]] Vector3 groundOf(const Matrix &world);

    void setBoxPose(const FrameView &view, const scene::MysteryBox &box);

    [[nodiscard]] Vector3 coreOf(const FrameView &view, const scene::MysteryBox &box, const Matrix &world);

    [[nodiscard]] Vector3 giftPlace(const FrameView &view, const scene::MysteryBox &box, const Matrix &world, std::size_t gift, float age);
}
