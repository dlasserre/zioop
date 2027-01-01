#pragma once

#include <raylib.h>

#include "zioop/gui/assets.hpp"
#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    // A waterfall and its pond, beside the arena: they shape the ground, and draw their own water.
    class Pond {
    public:
        struct Spot {
            Vector3 position;
            float height;
            float angle;
            bool bush{false};
        };

        using Heights = std::function<float(float, float)>;

        Pond() = default;
        Pond(const Pond &) = delete;
        Pond &operator=(const Pond &) = delete;
        ~Pond() = default;

        // Needs an OpenGL context.
        // Calls "loaded" after each file.
        void load(const std::function<void()> &loaded);

        void unload();

        // Chooses the place and the level of the water. "natural" is the ground before it is dug.
        void settle(std::size_t width, std::size_t height, const Heights &natural);

        // Height of the ground once the pond is dug and the hill of the waterfall raised.
        [[nodiscard]] float shape(float x, float z, float natural) const;

        // 0 in the water and on the cliff, 1 in the meadow.
        [[nodiscard]] float meadow(float x, float z) const;

        // 1 where the damp ground around the cliff is covered with moss.
        [[nodiscard]] float moss(float x, float z) const;

        // Nothing tall may grow between the pond and the players.
        [[nodiscard]] bool hides(Vector2 position) const;

        // Builds the bed, the surface and the plants, on the finished ground.
        // The same water goes on in the brook: "stream" is the middle of its surface, "brook" the distance to it.
        void build(const Heights &ground, const std::vector<Vector3> &stream, const Heights &brook);

        void clear();

        // Rocks and bushes to place on the shore and around the cliff.
        [[nodiscard]] const std::vector<Spot> &surroundings() const { return m_surroundings; }

        // Ends of the capsules taken by the pond, the cliff and the brook.
        struct Area {
            Vector2 from, to;
            float radius;
        };
        [[nodiscard]] std::vector<Area> areas() const;

        // The foot of the waterfall.
        [[nodiscard]] Vector2 center() const { return m_origin; }

        // Where the water leaves the pond.
        [[nodiscard]] Vector2 outlet() const { return toWorld(-2.25f, 1.9f); }
        [[nodiscard]] float level() const { return m_level; }

        // To call before the ground is drawn: tells the lit shader where the water is.
        void prepare(const Lighting &lighting, float time) const;

        void draw(const Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const Lighting &lighting, float time) const;

        // Spray at the foot of the fall. To draw last, without depth mask.
        void drawMist(const Camera3D &camera, float time, float night) const;

    private:
        enum class Item : std::size_t {
            Cliff, Wreck, Chest, PadLarge, PadMedium, PadSmall, LotusPink, LotusWhite, LotusBud, ReedA, ReedB, ReedC, KoiA, KoiB, KoiC, KoiD, Count
        };

        struct Placed {
            Item item;
            Vector3 position;
            float scale;
            float angle;
            float phase;
        };

        struct Fish {
            Placed body;
            Vector3 stroke; // See Lighting::setSwim.
        };

        [[nodiscard]] Vector2 toLocal(float x, float z) const;
        [[nodiscard]] Vector2 toWorld(float x, float z) const;
        [[nodiscard]] float shoreAt(Vector2 local) const; // Distance to the shore, negative in the water.
        [[nodiscard]] float hillAt(Vector2 local) const;
        [[nodiscard]] float brookAt(Vector2 local) const;
        [[nodiscard]] static Matrix transformOf(const Placed &placed);
        [[nodiscard]] std::array<Fish, 6> fishAt(float time) const;

        void drawItem(const Lighting &lighting, const Placed &placed, float distance) const;
        void drawFish(const Lighting &lighting, const Fish &fish, float distance) const;
        void drawBed(const Lighting &lighting) const;
        void copyScene() const;
        void drawSurface(const Lighting &lighting, float time) const;
        void drawFall(const Lighting &lighting, float time) const;

        std::array<LoadedModel, static_cast<std::size_t>(Item::Count)> m_models{};
        Model m_fall{};
        Texture2D m_pebbles{};
        Texture2D m_puff{};
        Material m_material{};
        Shader m_waterShader{};
        Shader m_fallShader{};
        int m_waterTimeLoc{-1};
        int m_waterFrameLoc{-1};
        int m_waterImpactsLoc{-1};
        int m_fallTimeLoc{-1};

        mutable RenderTexture2D m_scene{}; // What is under the surface, seen through the waves.

        bool m_ready{false};
        Vector2 m_origin{};
        float m_level{0.0f};
        std::array<Mesh, 2> m_bed{}; // The pond, then the brook.
        std::array<Mesh, 2> m_surface{};
        BoundingBox m_brook{};
        std::vector<Placed> m_still;    // Under the water, or standing in it.
        std::vector<Placed> m_floating; // Drawn over the surface.
        std::vector<Spot> m_surroundings;
    };
}
