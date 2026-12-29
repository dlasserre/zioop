#pragma once

#include "zioop/gui/frame_view.hpp"


namespace gui::render {
    // Draws the lightning in two steps: a deep blue edge that shows by day, then the light itself.
    class Lightning {
    public:
        static constexpr Color Cold{70, 215, 255, 255};
        static constexpr Color Core{225, 255, 255, 255};

        Lightning(const FrameView &view, const bool light): m_view(view), m_light(light) {}

        // A broken line from one point to another. Wander: how far it leaves the straight line.
        void arc(Vector3 from, Vector3 to, float width, float wander, int seed, float strength) const;

        void glow(Vector3 position, float size, Color color, float strength) const;

    private:
        const FrameView &m_view;
        bool m_light;

        void segment(Vector3 from, Vector3 to, float width, float strength) const;

        void ribbon(Vector3 from, Vector3 to, float width, Color color) const;
    };
}
