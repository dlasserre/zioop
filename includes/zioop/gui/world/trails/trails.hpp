#pragma once

#include <raylib.h>

#include "zioop/gui/render/frame_view.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/trails/clods.hpp"
#include "zioop/gui/world/trails/trail_effects.hpp"
#include "zioop/gui/world/trails/trail_map.hpp"
#include "zioop/gui/world/trails/trail_step.hpp"

import std;

namespace gui::world {
    class Trails {
    public:
        Trails() = default;
        Trails(const Trails &) = delete;
        Trails &operator=(const Trails &) = delete;
        ~Trails() = default;

        void load() { m_map.load(); }

        void unload() { m_map.unload(); }

        void settle(std::size_t width, std::size_t height);

        void update(float deltaTime, const render::FrameView &view);

        void collectLights(std::vector<render::PointLight> &lights, float night) const;

        void paint(render::Lighting &lighting, const float time) const { m_map.paint(m_steps, lighting, time); }

        void drawEarth(const render::FrameView &view) const { m_clods.draw(view); }

        void drawRocks(const render::FrameView &view) const { drawTrailRocks(m_steps, view); }

        void drawEffects(const render::FrameView &view, const float night) const { drawTrailEffects(m_steps, view, night); }

    private:
        struct Walker {
            Vector3 last;
            bool left{false};
            float still{0.0f};
        };

        void walk(std::size_t id, Vector3 feet, const scene::AgentMotion &motion, float deltaTime, const Terrain &terrain);

        void holdGround(const TrailStep &here, bool still);

        std::vector<TrailStep> m_steps;
        Clods m_clods;
        std::map<std::size_t, Walker> m_walkers;
        TrailMap m_map;
        int m_nextSeed{0};
    };
}
