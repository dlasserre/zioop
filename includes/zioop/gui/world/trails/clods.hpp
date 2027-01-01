#pragma once

#include <raylib.h>

#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/world/trails/trail_step.hpp"

import std;

namespace gui::world {
    class Clods {
    public:
        void clear() { m_clods.clear(); }

        void update(float deltaTime);

        void throwFrom(const TrailStep &step, const Terrain &terrain);

        void draw(const render::FrameView &view) const;

    private:
        struct Clod {
            Vector3 start;
            Vector3 rest;
            float size;
            float air;
            float life;
            int seed;
            Color color;
            float age{0.0f};
        };

        std::vector<Clod> m_clods;
    };
}
