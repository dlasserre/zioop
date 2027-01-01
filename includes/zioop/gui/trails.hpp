#pragma once

#include <raylib.h>

#include "zioop/gui/frame_view.hpp"
#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    class Trails {
    public:
        Trails() = default;
        Trails(const Trails &) = delete;
        Trails &operator=(const Trails &) = delete;
        ~Trails() = default;

        void load();

        void unload();

        void settle(std::size_t width, std::size_t height);

        void update(float deltaTime, const FrameView &view);

        void collectLights(std::vector<PointLight> &lights, float night) const;

        void paint(Lighting &lighting, float time) const;

        void drawEarth(const FrameView &view) const;

        void drawRocks(const FrameView &view) const;

        void drawEffects(const FrameView &view, float night) const;

    private:
        static constexpr int MAX_LEVEL = 5;

        enum class Trace { Fire, Earth, Storm, Light };

        struct Step {
            Trace trace;
            Vector3 place;
            Vector3 last;
            float size;
            int level;
            int seed;
            std::size_t owner;
            bool rest{false};
            float age{0.0f};

            [[nodiscard]] float grow(const float small, const float big) const {
                return std::lerp(small, big, static_cast<float>(level - 1) / static_cast<float>(MAX_LEVEL - 1));
            }
        };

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

        struct Walker {
            Vector3 last;
            bool left{false};
            float still{0.0f};
        };

        [[nodiscard]] static Trace traceOf(const scene::AgentMotion &motion);

        [[nodiscard]] static int levelOf(const scene::AgentMotion &motion);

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
        Vector2 m_corner{};
        Vector2 m_size{};
        Texture2D m_foot{};
        Texture2D m_furrow{};
        Texture2D m_ring{};
    };
}
