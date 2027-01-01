#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    void DrawAgents(const FrameView &view);

    // The bells of the lanterns let the light through: they come after everything solid.
    void DrawBells(const FrameView &view);
}
