#include "zioop/gui/scene/agent_animation.hpp"

import std;
import zioop.core.types;


namespace gui::scene {
    constexpr float MoveDuration = 0.70f;
    constexpr float FrameDuration = 1.0f / 60.0f;
    constexpr float BlendDuration = 0.12f;
    constexpr float TurnSpeed = 14.0f;
    constexpr float EvolutionRise = 0.44f; // Time from the level up to the top of the jump.
    constexpr float EvolutionFade = 0.60f;
    constexpr float GrowthSpeed = 7.0f;
    constexpr float ThoughtDelay = 0.35f;   // A shorter thought is not shown: it would only blink.
    constexpr float ThoughtMinimum = 0.9f;  // Once shown, it stays long enough to be seen.
    constexpr float ThoughtFade = 0.2f;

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
        if (action == "TAKE" || action == "HEAL") {
            return mesh.takeAnimation;
        }
        if (action == "RITUAL" || action == "INVOCATION") {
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

    static void LeaveAnimation(AgentMotion &motion) {
        motion.previousAnimation = motion.animation;
        motion.previousFrame = motion.frame;
        motion.previousShare = 1.0f;
    }

    void PlayOnce(AgentMotion &motion, const int animation) {
        if (animation < 0) {
            return;
        }
        motion.actionAnimation = animation;
        if (motion.animation == animation) {
            LeaveAnimation(motion);
            motion.frame = 0;
            motion.animationTimer = 0.0f;
        }
    }

    static void AdvanceEvolution(AgentMotion &motion, const float deltaTime) {
        motion.growth += (1.0f - motion.growth) * (1.0f - std::exp(-GrowthSpeed * deltaTime));
        if (!motion.evolution) {
            motion.evolutionLight = std::max(0.0f, motion.evolutionLight - deltaTime / EvolutionFade);
            return;
        }
        motion.evolutionLight += deltaTime / EvolutionRise;
        if (motion.evolutionLight < 1.0f) {
            return;
        }
        motion.evolutionLight = 1.0f;
        motion.growth = motion.body->height / motion.evolution->height;
        motion.body = std::exchange(motion.evolution, nullptr);
        // The same movement can be shorter with the new body.
        const auto keepInside = [&](const int animation, int &frame) {
            if (animation >= 0) {
                frame = std::min(frame, motion.body->animations[animation].frameCount - 1);
            }
        };
        keepInside(motion.animation, motion.frame);
        keepInside(motion.previousAnimation, motion.previousFrame);
    }

    void TakeBlow(AgentMotion &motion, const Blow &blow) {
        const float strength = 0.04f + 0.012f * static_cast<float>(std::min<std::size_t>(blow.level, 4));
        motion.push = {blow.direction.x * strength, 0.0f, blow.direction.z * strength};
        motion.pushTime = 0.0f;
        // Too many marks would hide the skin: the oldest one makes room.
        const auto open = std::ranges::find_if(motion.wounds, [](const Wound &wound) { return wound.closing < 0.0f; });
        if (motion.wounds.size() >= Wound::Most) {
            motion.wounds.erase(motion.wounds.begin());
        } else if (motion.wounds.size() + 1 == Wound::Most && open != motion.wounds.end()) {
            open->closing = 0.0f;
        }
        motion.wounds.push_back({.weapon = blow.weapon, .level = blow.level, .seed = blow.seed});
    }

    void CloseWounds(AgentMotion &motion) {
        for (Wound &wound: motion.wounds) {
            wound.closing = std::max(wound.closing, 0.0f);
        }
    }

    static void AdvanceWounds(AgentMotion &motion, const float deltaTime) {
        for (Wound &wound: motion.wounds) {
            wound.age += deltaTime;
            if (wound.closing >= 0.0f) {
                wound.closing += deltaTime;
            }
        }
        std::erase_if(motion.wounds, [](const Wound &wound) { return wound.closing >= Wound::CloseDuration; });
    }

    static void AdvanceThought(AgentMotion &motion, const float deltaTime) {
        motion.thinkingTime = motion.thinking ? motion.thinkingTime + deltaTime : 0.0f;
        const bool shown = motion.thinkingTime >= ThoughtDelay ||
                           (motion.thoughtTime > 0.0f && motion.thoughtTime < ThoughtMinimum);
        motion.thoughtTime = shown ? motion.thoughtTime + deltaTime : 0.0f;
        const float step = deltaTime / ThoughtFade;
        motion.thought = std::clamp(motion.thought + (shown ? step : -step), 0.0f, 1.0f);
        // A message or a ritual takes the place at once: the bubble fades back after it.
        motion.quiet = motion.speaking || motion.ritual ? 0.0f : std::min(1.0f, motion.quiet + step);
    }

    void AdvanceMotion(AgentMotion &motion, const float deltaTime) {
        AdvanceEvolution(motion, deltaTime);
        AdvanceWounds(motion, deltaTime);
        AdvanceThought(motion, deltaTime);
        motion.age += deltaTime;
        const assets::ModelRender &model = *motion.body;
        motion.facing += std::remainder(motion.rotation - motion.facing, 360.0f) * (1.0f - std::exp(-TurnSpeed * deltaTime));
        motion.previousShare = std::max(0.0f, motion.previousShare - deltaTime / BlendDuration);
        motion.elapsed += deltaTime;
        motion.ritualTime = motion.ritual ? motion.ritualTime + deltaTime : 0.0f;
        if (motion.hitDelay >= 0.0f) {
            motion.hitDelay -= deltaTime;
            if (motion.hitDelay < 0.0f) {
                PlayOnce(motion, model.hitAnimation);
            }
        }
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
        // Thrown back at once, then it slowly comes back to its place.
        constexpr float PushPeak = 0.07f;
        motion.pushTime += deltaTime;
        const float push = motion.pushTime / PushPeak * std::exp(1.0f - motion.pushTime / PushPeak);
        motion.current.x += motion.push.x * push;
        motion.current.z += motion.push.z * push;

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
            LeaveAnimation(motion);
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

    void WalkAround(AgentMotion &motion, const Obstacle &obstacle) {
        const auto relative = [&](const Vector3 &position) {
            return Vector2{position.x - obstacle.center.x, position.z - obstacle.center.y};
        };
        const float t = std::clamp(motion.elapsed / MoveDuration, 0.0f, 1.0f);
        const Vector2 from = relative(motion.from), to = relative(motion.target), step{to.x - from.x, to.y - from.y};
        const float lengthSqr = step.x * step.x + step.y * step.y;
        if (t >= 1.0f || lengthSqr <= 0.0f) {
            return;
        }
        // Closest point of the straight way: far enough, there is nothing to avoid.
        const float nearest = std::clamp(-(from.x * step.x + from.y * step.y) / lengthSqr, 0.0f, 1.0f);
        if (std::hypot(from.x + step.x * nearest, from.y + step.y * nearest) >= obstacle.radius) {
            return;
        }
        // Turns around the center, by the shorter side, instead of crossing it.
        const float start = std::atan2(from.y, from.x);
        const float angle = start + std::remainder(std::atan2(to.y, to.x) - start, 2.0f * PI) * t;
        const Vector2 straight = relative(motion.current);
        const float distance = std::max(std::hypot(straight.x, straight.y), obstacle.radius);
        motion.current.x = obstacle.center.x + std::cos(angle) * distance;
        motion.current.z = obstacle.center.y + std::sin(angle) * distance;
    }

    void AdvanceCorpse(Corpse &corpse, const float deltaTime) {
        corpse.age += deltaTime;
        // Once the blow has landed, the monster stops where it stands: only the effect goes on.
        if (corpse.peaceful || corpse.age < 0.0f) {
            AdvanceMotion(corpse.motion, deltaTime);
        }
    }

    bool IsGone(const Corpse &corpse) {
        const bool leavesMark = !corpse.peaceful && corpse.motion.body->detailed;
        return corpse.age >= (corpse.peaceful ? LeaveDuration : leavesMark ? MarkDuration : DeathDuration);
    }

    // Slow at both ends.
    static float Progress(const float time, const float from, const float to) {
        const float t = std::clamp((time - from) / (to - from), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    float Presence(const AgentMotion &motion) {
        return Progress(motion.age, 0.40f, 1.25f);
    }

    float Presence(const Corpse &corpse) {
        return 1.0f - (corpse.peaceful ? Progress(corpse.age, 0.10f, 1.70f) : Progress(corpse.age, 0.0f, 1.20f));
    }
}
