#pragma once

#include <raylib.h>

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    // What the monsters leave behind them when they walk. The dragon burns the ground, the golem ploughs it,
    // the storm beast fills it with lightning, and the others wake up a living light. Then the grass grows again.
    // The higher the level, the bigger the trace, and each level adds something to it.
    // Under a monster that stands still, the ground stays damaged until it leaves.
    class Trails {
    public:
        Trails() = default;
        Trails(const Trails &) = delete;
        Trails &operator=(const Trails &) = delete;
        ~Trails() = default;

        // Needs an OpenGL context.
        void load();

        void unload();

        // Makes a clean map for a new ground.
        void settle(std::size_t width, std::size_t height);

        // Adds the new steps of the monsters.
        void update(float deltaTime, const FrameView &view);

        void collectLights(std::vector<PointLight> &lights, float night) const;

        // Draws the steps in a map seen from above, for the shaders of the ground and of the grass.
        void paint(Lighting &lighting, float time) const;

        // The pieces of earth behind the golem.
        void drawEarth(const FrameView &view) const;

        // The rocks that a big golem lifts. In the shadow pass too.
        void drawRocks(const FrameView &view) const;

        // Flames, dust, lightning and sparks.
        void drawEffects(const FrameView &view, float night) const;

    private:
        static constexpr int MAX_LEVEL = 5;

        enum class Trace { Fire, Earth, Storm, Light };

        struct Step {
            Trace trace;
            Vector3 place;
            Vector3 last; // The step before.
            float size;   // 1 for the biggest monsters.
            int level;    // From 1 to 5.
            int seed;
            std::size_t owner;
            bool rest{false}; // The damaged ground under a monster that stands still.
            float age{0.0f};

            // A number that goes from "small" at the first level to "big" at the last one.
            [[nodiscard]] float grow(const float small, const float big) const {
                return std::lerp(small, big, static_cast<float>(level - 1) / static_cast<float>(MAX_LEVEL - 1));
            }
        };

        // A piece of earth behind the golem.
        struct Clod {
            Vector3 start;
            Vector3 rest;
            float size;
            float air; // Seconds before it falls on the ground.
            float life;
            int seed;
            Color color;
            float age{0.0f};
        };

        struct Walker {
            Vector3 last;
            bool left{false};
            float still{0.0f}; // Seconds since its last step.
        };

        [[nodiscard]] static Trace traceOf(const scene::AgentMotion &motion);

        [[nodiscard]] static int levelOf(const scene::AgentMotion &motion);

        // Keeps the ground damaged under a monster.
        void holdGround(const Step &here, bool still);

        void throwEarth(const Step &step, const Terrain &terrain);

        void drawFire(const FrameView &view, float night) const;

        void drawDust(const FrameView &view, float night) const;

        void drawStorm(const FrameView &view, bool light) const;

        void drawSparks(const FrameView &view) const;

        std::vector<Step> m_steps;
        std::vector<Clod> m_clods;
        std::map<std::size_t, Walker> m_walkers;
        int m_nextSeed{0};

        RenderTexture2D m_map{};
        Vector2 m_corner{}; // Of the map, in the world.
        Vector2 m_size{};
        Texture2D m_foot{}; // Brushes: a soft round spot, two furrows, a thin ring.
        Texture2D m_furrow{};
        Texture2D m_ring{};
    };
}
