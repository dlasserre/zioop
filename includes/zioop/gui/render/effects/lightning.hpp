#pragma once

#include "zioop/gui/render/frame_view.hpp"


namespace gui::render {
    class Lightning {
    public:
        static constexpr Color Cold{70, 215, 255, 255};
        static constexpr Color Core{225, 255, 255, 255};

        Lightning(const FrameView &view, const bool light): m_view(view), m_light(light) {}

        void arc(Vector3 from, Vector3 to, float width, float wander, int seed, float strength) const;

        void glow(Vector3 position, float size, Color color, float strength) const;

    private:
        const FrameView &m_view;
        bool m_light;

        void segment(Vector3 from, Vector3 to, float width, float strength) const;

        void ribbon(Vector3 from, Vector3 to, float width, Color color) const;
    };
}
