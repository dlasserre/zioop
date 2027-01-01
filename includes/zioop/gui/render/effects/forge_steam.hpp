#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    [[nodiscard]] float ForgeCharge(const scene::AgentMotion &motion);

    [[nodiscard]] float ForgeStrike(const scene::AgentMotion &motion);

    [[nodiscard]] int ForgeLevel(const scene::AgentMotion &motion);

    [[nodiscard]] Vector3 ForgeTarget(const FrameView &view, const scene::AgentMotion &motion);

    void DrawSteam(const FrameView &view, Vector3 position, float size, float strength, float night);

    void DrawHotSpark(const FrameView &view, Vector3 position, Vector3 speed, float width, float strength, bool light);

    void DrawForge(const FrameView &view, float night);
}
