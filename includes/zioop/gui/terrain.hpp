#pragma once

#include <raylib.h>


#include "zioop/gui/assets.hpp"
#include "zioop/gui/audio/sound_source.hpp"
#include "zioop/gui/grass.hpp"
#include "zioop/gui/lighting.hpp"
#include "zioop/gui/fountain.hpp"
#include "zioop/gui/pond.hpp"
#include "zioop/gui/island.hpp"
#include "zioop/gui/scene/agent_animation.hpp"

import std;

namespace gui {
    [[nodiscard]] float hash01(int x, int z, unsigned seed);

    class Terrain {
    public:
        Terrain() = default;
        Terrain(const Terrain &) = delete;
        Terrain &operator=(const Terrain &) = delete;
        ~Terrain() = default;

        // Calls "loaded" after each file.
        void loadProps(const std::function<void()> &loaded);

        // True when it builds a new ground.
        bool ensure(std::size_t width, std::size_t height, Texture2D texture);

        [[nodiscard]] float heightAt(float x, float z) const;

        void draw(const Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const Lighting &lighting, float time) const;

        void drawGlow(const Camera3D &camera, float time, float night) const;

        // The filmed fire, also used by the monsters. Between beginFlames and endFlames, the red of the color
        // is the start in the film, the green the brightness and the blue what is left of the flame.
        void beginFlames(float time) const;

        void endFlames() const;

        [[nodiscard]] const Texture2D &torchFire() const {
            return m_torchFire;
        }

        [[nodiscard]] const Texture2D &campFire() const {
            return m_campFire;
        }

        void collectLights(std::vector<PointLight> &lights, float time, float night) const;

        // The water and the fires, for the ears.
        [[nodiscard]] std::vector<audio::SoundSource> soundSources() const;

        // The top of each bush of the island.
        [[nodiscard]] std::vector<Vector3> bushes() const;

        // One of the rocks of the landscape.
        [[nodiscard]] const LoadedModel &rock(int seed) const;

        void unload();

        // The fountain, that the monsters must walk around.
        [[nodiscard]] std::optional<scene::Obstacle> obstacle() const;

    private:
        enum class Kind : std::size_t { Tree, Birch, Pine, Bush, Rock, Grass, Flower, Deco, Torch, Bonfire, Fence, Slab, Menhir, Medallion, Count };

        struct Instance {
            std::size_t prop;
            Matrix transform;
            bool castsShadow;
            int flame{-1};
            bool sways{false};
        };

        struct Flame {
            Vector3 position;
            Vector3 foot; // Bottom center of the filmed flame.
            bool torch;
            float size;
            float lightRadius;
            float lightStrength;
        };

        struct Footprint {
            Vector2 from;
            Vector2 to;
            float radius;
        };

        void scatter();

        void surroundPond();

        void scatterSolids();

        void scatterGround();

        void layArena();

        // The meadow, the trees and the loose stones of the small islands.
        void dressIslets();

        bool place(Kind kind, float roll, Vector3 position, float height, float angle);

        bool placeScaled(Kind kind, std::size_t prop, Vector3 position, float scale, float angle);

        void surroundWithFence();

        void addFlame(Kind kind, Vector3 position, float height, float angle);

        [[nodiscard]] bool blocked(Vector2 position, float radius) const;

        void drawInstance(const Lighting &lighting, const Instance &instance, float time, float distance) const;

        [[nodiscard]] Mesh buildIslet(const Island::Islet &islet) const;
        [[nodiscard]] Mesh buildChunk(int cx0, int cz0, int cellsX, int cellsZ) const;
        [[nodiscard]] float naturalHeightAt(float x, float z) const; // Before the pond is dug.
        [[nodiscard]] float outsideDistance(float x, float z) const;
        [[nodiscard]] Vector3 normalAt(float x, float z) const;
        [[nodiscard]] float meadowAt(float x, float z, float bare) const;
        [[nodiscard]] float lawnAt(float x, float z) const;
        [[nodiscard]] float pathAt(float x, float z) const;
        [[nodiscard]] float pathLine(int side, float along) const;
        [[nodiscard]] Vector2 arenaCenter() const;
        [[nodiscard]] bool hasFountain() const;
        [[nodiscard]] bool hasCircle() const;
        [[nodiscard]] static float distanceTo(const Footprint &footprint, Vector2 position);

        void growGrass(int cx0, int cz0);

        void drawFlames(const Camera3D &camera, float time) const;

        void clearChunks();

        std::size_t m_width{0};
        std::size_t m_height{0};
        Material m_material{};
        std::vector<Mesh> m_chunks;
        Grass m_grass;
        Pond m_pond;
        Island m_island;
        Fountain m_fountain;

        std::vector<LoadedModel> m_props;
        std::array<std::vector<std::size_t>, static_cast<std::size_t>(Kind::Count)> m_kinds{};
        std::vector<Instance> m_instances;
        std::vector<Footprint> m_footprints;
        std::vector<Flame> m_flames;
        Texture2D m_glow{};
        Texture2D m_torchFire{};
        Texture2D m_campFire{};
        Shader m_flameShader{};
        int m_flameTimeLoc{-1};
    };
}
