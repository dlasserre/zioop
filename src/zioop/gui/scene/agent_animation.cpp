#include "zioop/gui/scene/agent_animation.hpp"

import std;
import zioop.core.types;


namespace gui::scene {
    constexpr float MoveDuration = 0.70f;
    constexpr float FrameDuration = 1.0f / 60.0f;

    Vector3 LookVector(const int direction) {
        switch (static_cast<core::Direction>(direction)) {
            case core::Direction::NORTH: return {0.0f, 0.0f, -1.0f};
            case core::Direction::SOUTH: return {0.0f, 0.0f, 1.0f};
            case core::Direction::EAST: return {1.0f, 0.0f, 0.0f};
            case core::Direction::WEST: return {-1.0f, 0.0f, 0.0f};
        }
        return {0.0f, 0.0f, -1.0f};
    }

    int ActionAnimation(const assets::ModelRender &mesh, const std::string &action) {
        if (action == "ATTACK") {
            return mesh.attackAnimation;
        }
        if (action == "TAKE") {
            return mesh.takeAnimation;
        }
        if (action == "RITUAL") {
            return mesh.ritualAnimation;
        }
        return -1;
    }

    void Face(AgentMotion &motion, const Vector3 from, const Vector3 to) {
        const float dx = to.x - from.x;
        const float dz = to.z - from.z;
        if (dx != 0.0f || dz != 0.0f) {
            motion.rotation = std::atan2(dx, dz) * RAD2DEG;
        }
    }

    void PlayOnce(AgentMotion &motion, const int animation) {
        if (animation < 0) {
            return;
        }
        motion.actionAnimation = animation;
        if (motion.animation == animation) {
            motion.frame = 0;
            motion.animationTimer = 0.0f;
        }
    }

    void AdvanceMotion(AgentMotion &motion, const assets::ModelRender &model, const float deltaTime) {
        motion.elapsed += deltaTime;
        motion.ritualTime = motion.ritual ? motion.ritualTime + deltaTime : 0.0f;
        motion.burst = std::max(0.0f, motion.burst - deltaTime);
        if (motion.lookTime >= 0.0f) {
            motion.lookTime += deltaTime;
            if (motion.lookTime > LookDuration) {
                motion.lookTime = -1.0f;
            }
        }

        const float t = std::clamp(
            motion.elapsed / MoveDuration,
            0.0f,
            1.0f
        );

        motion.current = {
            motion.from.x + (motion.target.x - motion.from.x) * t,
            motion.from.y + (motion.target.y - motion.from.y) * t,
            motion.from.z + (motion.target.z - motion.from.z) * t
        };

        const bool moving = motion.elapsed < MoveDuration;
        int animation = model.idleAnimation;
        if (moving) {
            animation = model.walkAnimation;
        } else if (motion.actionAnimation >= 0) {
            animation = motion.actionAnimation;
        } else if (motion.ritual && model.ritualAnimation >= 0) {
            animation = model.ritualAnimation;
        }

        if (animation != motion.animation) {
            motion.animation = animation;
            motion.frame = 0;
            motion.animationTimer = 0.0f;
        }

        if (animation < 0) {
            return;
        }

        const int frameCount = model.animations[animation].frameCount;
        const bool playOnce = !moving && animation == motion.actionAnimation;

        motion.animationTimer += deltaTime;

        while (motion.animationTimer >= FrameDuration) {
            motion.animationTimer -= FrameDuration;
            if (playOnce && motion.frame + 1 >= frameCount) {
                motion.actionAnimation = -1;
                break;
            }
            motion.frame = (motion.frame + 1) % frameCount;
        }
    }

    void AdvanceCorpse(Corpse &corpse, const assets::ModelRender &model, const float deltaTime) {
        if (model.deathAnimation < 0) {
            return;
        }
        const int lastFrame = model.animations[model.deathAnimation].frameCount - 1;
        if (corpse.frame >= lastFrame) {
            return;
        }
        corpse.animationTimer += deltaTime;
        while (corpse.frame < lastFrame && corpse.animationTimer >= FrameDuration) {
            corpse.animationTimer -= FrameDuration;
            ++corpse.frame;
        }
    }
}
