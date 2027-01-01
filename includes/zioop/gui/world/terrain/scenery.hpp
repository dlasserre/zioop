#pragma once

#include <raylib.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/terrain/ground.hpp"

import std;

namespace gui::world {
    class Scenery {
    public:
        enum class Kind : std::size_t {
            Tree, Birch, Pine, Bush, Rock, Grass, Flower, Deco, Torch, Bonfire, Fence, Slab, Menhir, Medallion, Count
        };

        struct Footprint {
            Vector2 from;
            Vector2 to;
            float radius;
        };

        explicit Scenery(const Ground &ground) : m_ground(ground) {
        }

        Scenery(const Scenery &) = delete;

        Scenery &operator=(const Scenery &) = delete;

        void load(const std::function<void()> &loaded);

        void clear();

        void unload();

        bool place(Kind kind, float roll, Vector3 position, float height, float angle);

        bool placeScaled(Kind kind, std::size_t prop, Vector3 position, float scale, float angle);

        void placeAloft(Kind kind, float roll, Vector3 position, float height, const Matrix &rotation);

        void attachFlame(int flame) { m_instances.back().flame = flame; }

        void block(const Footprint &footprint) { m_footprints.push_back(footprint); }

        void widenLastFootprint(const float margin) { m_footprints.back().radius += margin; }

        [[nodiscard]] const std::vector<std::size_t> &variants(Kind kind) const;

        [[nodiscard]] std::size_t variant(Kind kind, float roll) const;

        [[nodiscard]] std::vector<Footprint> footprintsAround(Vector2 middle, float reach) const;

        [[nodiscard]] static float distanceTo(const Footprint &footprint, Vector2 position);

        void draw(const render::Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const render::Lighting &lighting, float time) const;

        [[nodiscard]] std::vector<Vector3> bushes() const;

        [[nodiscard]] const assets::LoadedModel &rock(int seed) const;

    private:
        struct Instance {
            std::size_t prop;
            Matrix transform;
            bool castsShadow;
            int flame{-1};
            bool sways{false};
        };

        struct Settling {
            float footprint;
            bool solid;
            bool castsShadow;
        };

        [[nodiscard]] static Settling settlingOf(Kind kind, float halfWidth);

        [[nodiscard]] bool blocked(Vector2 position, float radius) const;

        void drawInstance(const render::Lighting &lighting, const Instance &instance, float time, float distance) const;

        const Ground &m_ground;
        std::vector<assets::LoadedModel> m_props;
        std::array<std::vector<std::size_t>, static_cast<std::size_t>(Kind::Count)> m_kinds{};
        std::vector<Instance> m_instances;
        std::vector<Footprint> m_footprints;
    };
}
