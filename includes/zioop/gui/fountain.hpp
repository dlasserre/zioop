#pragma once

#include <raylib.h>

#include "zioop/gui/assets.hpp"
#include "zioop/gui/lighting.hpp"

import std;

namespace gui {
    // The fountain in the middle of the arena: carved stone, three basins and the streams between them.
    class Fountain {
    public:
        static constexpr float RADIUS = 0.36f; // Of the stone on the ground, in cells.

        Fountain() = default;
        Fountain(const Fountain &) = delete;
        Fountain &operator=(const Fountain &) = delete;
        ~Fountain() = default;

        // Needs an OpenGL context.
        // Calls "loaded" after each file.
        void load(const std::function<void()> &loaded);

        void unload();

        // Stands the fountain on the ground, at this place.
        void place(Vector3 position);

        void remove() { m_placed = false; }

        // The stone and the water of the basins.
        void draw(const Lighting &lighting, const Camera3D &camera, float time) const;

        void drawShadowCasters(const Lighting &lighting) const;

        // The streams and the drops, see-through: after everything else, or they would hide who walks behind.
        void drawStreams(const Camera3D &camera, float time, float night) const;

        // At night, a soft light comes out of the water.
        void collectLights(std::vector<PointLight> &lights, float time, float night) const;

    private:
        // A disc of still water, and what is below it. The sizes are in cells, before the scale of the model.
        struct Basin {
            float level;
            float radius;
            float depth;
            float pillar; // Half width of the stone in the middle.
            float lobes;
        };
        static const std::array<Basin, 3> BASINS;

        [[nodiscard]] static Mesh makeDisc(const Basin &basin);

        [[nodiscard]] Vector3 toWorld(float radius, float angle, float height) const;

        LoadedModel m_stone{};
        Model m_streams{};
        std::array<Mesh, 3> m_discs{};
        Texture2D m_mosaic{};
        Texture2D m_puff{};
        Material m_material{};

        Shader m_basinShader{};
        int m_basinTimeLoc{-1};
        int m_basinLoc{-1};
        int m_basinNumberLoc{-1};
        int m_basinTurnLoc{-1};
        Shader m_streamShader{};
        int m_streamTimeLoc{-1};
        int m_streamShadowLoc{-1};

        Matrix m_transform{};
        Vector3 m_position{};
        bool m_placed{false};
    };
}
