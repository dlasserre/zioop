#pragma once

#include <raylib.h>

#include "zioop/gui/scene/snapshot.hpp"
#include "zioop/gui/render/lighting/lighting.hpp"
#include "zioop/gui/world/terrain/terrain.hpp"
#include "zioop/gui/world/water.hpp"
#include "zioop/gui/render/creature.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/scene_state.hpp"

import std;


namespace gui::render {
    struct FrameView {
        const Camera3D &camera;
        const scene::MatrixSnapshot &snapshot;
        const scene::SceneState &scene;
        const assets::AssetLibrary &assets;
        const world::Terrain &terrain;
        const Lighting &lighting;
        const world::Water &water;
        const CreatureShader &creatures;
        float elapsed;
        std::optional<std::size_t> selected{};

        [[nodiscard]] Vector3 agentFeet(std::size_t id, const scene::AgentView &agent) const {
            const auto motion = scene.motions().find(id);
            auto feet = motion == scene.motions().end() ? agent.position : motion->second.current;
            feet.y = terrain.heightAt(feet.x, feet.z);
            return feet;
        }

        [[nodiscard]] Vector3 corpseFeet(const scene::Corpse &corpse) const {
            const Vector3 place = corpse.motion.current;
            return {place.x, terrain.heightAt(place.x, place.z), place.z};
        }

        [[nodiscard]] static Pose agentPose(const scene::AgentMotion &motion) {
            return {
                .animation = motion.animation,
                .frame = motion.frame,
                .previousAnimation = motion.previousAnimation,
                .previousFrame = motion.previousFrame,
                .previousShare = motion.previousShare
            };
        }

        [[nodiscard]] const assets::ModelRender &agentBody(std::size_t id, const scene::AgentView &agent) const {
            const auto motion = scene.motions().find(id);
            return motion == scene.motions().end() ? assets.agent(agent.model, agent.level) : *motion->second.body;
        }
    };
}
