#pragma once

#include <raylib.h>

#include "zioop/gui/lighting.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/combat.hpp"

import std;

namespace gui {
    // One moment of a movement. While it changes, the pose is a mix of the old movement and the new one.
    struct Pose {
        int animation{-1};
        int frame{0};
        int previousAnimation{-1};
        int previousFrame{0};
        float previousShare{0.0f}; // From 1, only the old movement, to 0, only the new one.
    };

    // How much of a body is there: it appears when it is born, and vanishes when it dies.
    struct Melt {
        float presence{1.0f}; // 1: whole, 0: nothing is left.
        float rise{0.0f};     // 1: it comes from the feet to the head, 0: from everywhere at once.
        bool shards{false};   // It breaks into shards instead of burning away.
        Vector3 edge{};       // Light of the holes and of the cracks.
    };

    // Draws the detailed monsters. Their skin is moved by the graphics card, and their pictures give
    // the relief of the scales, the shine of the eyes and the spots that glow.
    class CreatureShader {
    public:
        CreatureShader();

        ~CreatureShader();

        CreatureShader(const CreatureShader &) = delete;

        CreatureShader &operator=(const CreatureShader &) = delete;

        // Once per picture, before the first creature.
        void prepare(const Lighting &lighting) const;

        void setPose(const assets::ModelRender &body, const Pose &pose) const;

        void draw(
            const Lighting &lighting,
            const assets::ModelRender &body,
            const Matrix &transform,
            Vector3 glow,
            float ember,
            const Melt &melt = {},
            std::span<const scene::Wound> wounds = {}
        ) const;

        // The see-through parts, like the bell of a lantern. After everything solid, from far to near.
        void drawGlass(
            const Lighting &lighting,
            const assets::ModelRender &body,
            const Matrix &transform,
            Vector3 glow,
            float ember,
            const Melt &melt = {}
        ) const;

        void drawOutline(const Model &model, const Matrix &transform) const;

    private:
        struct MeltLocations {
            int presence{-1};
            int rise{-1};
            int shards{-1};
            int height{-1};
        };

        static MeltLocations findMelt(Shader shader);

        static void setMelt(Shader shader, const MeltLocations &locations, const Melt &melt, float height);

        void setBody(const assets::ModelRender &body, Vector3 glow, float ember, const Melt &melt, bool glass) const;

        void setWounds(const assets::ModelRender &body, std::span<const scene::Wound> wounds) const;

        Shader m_skin{};
        Shader m_depth{};
        Shader m_outline{};
        int m_glowLoc{-1};
        int m_emberLoc{-1};
        int m_edgeLoc{-1};
        int m_metalLoc{-1};
        int m_glassLoc{-1};
        int m_pixelSizeLoc{-1};
        int m_woundCountLoc{-1};
        int m_woundNeckLoc{-1};
        int m_woundPlaceLoc{-1};
        int m_woundAxisLoc{-1};
        int m_woundStateLoc{-1};
        MeltLocations m_skinMelt{};
        MeltLocations m_depthMelt{};
    };
}
