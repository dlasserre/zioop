#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    void drawLightBeam(const FrameView &view, Vector3 from, Vector3 to, float widthFrom, float widthTo, Color color, float strengthFrom, float strengthTo);

    void drawLightColumn(const FrameView &view, Vector3 base, float radiusLow, float radiusHigh, float height, Color color, float strengthLow, float strengthHigh);

    void drawSparkBurst(const FrameView &view, Vector3 middle, int count, float reach, float rise, float since, float duration, unsigned seed, Color color, Color pale);

    void drawShockRing(const FrameView &view, Vector3 ground, float reach, float since, float duration, Color color, float strength);

    void drawDriftingDust(const FrameView &view, Vector3 base, int count, float speed, float low, float high, float radiusLow, float radiusHigh, unsigned seed, Color color, Color pale, float strength);
}
