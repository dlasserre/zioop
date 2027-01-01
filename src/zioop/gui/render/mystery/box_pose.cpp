#include "zioop/gui/render/mystery/box_pose.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/mystery/box_timing.hpp"
#include "zioop/gui/render/placement.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr float FramesPerSecond = 1000.0f / 17.0f;
        constexpr float BlendDuration = 0.25f;

        const ModelAnimation &animationOf(const FrameView &view, const scene::MysteryBox &box, const BoxClip clip) {
            const auto &mystery = view.assets.mysteryBox(box.rarity);
            return mystery.body.get().animations[mystery.clips[static_cast<std::size_t>(clip)]];
        }

        int frameOf(const FrameView &view, const scene::MysteryBox &box, const BoxClip clip, const float age) {
            const int count = animationOf(view, box, clip).frameCount;
            const int frame = static_cast<int>(std::max(age, 0.0f) * FramesPerSecond);
            const bool loops = clip == BoxClip::Idle || clip == BoxClip::OpenIdle;
            return loops ? frame % std::max(count - 1, 1) : std::min(frame, count - 1);
        }
    }

    Matrix boxTransform(const FrameView &view, const scene::MysteryBox &box) {
        float ground = view.terrain.heightAt(box.cell.x, box.cell.y);
        for (int i = 0; i < 12; ++i) {
            const Vector3 offset = around(static_cast<float>(i) * PI / 6.0f, 0.38f, 0.0f);
            ground = std::max(ground, view.terrain.heightAt(box.cell.x + offset.x, box.cell.y + offset.z));
        }
        return placementTransform({box.cell.x, ground, box.cell.y}, box.facing, 1.0f);
    }

    Vector3 groundOf(const Matrix &world) {
        return {world.m12, world.m13, world.m14};
    }

    void setBoxPose(const FrameView &view, const scene::MysteryBox &box) {
        const auto &mystery = view.assets.mysteryBox(box.rarity);
        Pose pose{
            .animation = mystery.clips[static_cast<std::size_t>(box.clip)],
            .frame = frameOf(view, box, box.clip, box.age)
        };
        if (box.age < BlendDuration && box.clip != BoxClip::Spawn) {
            pose.previousAnimation = mystery.clips[static_cast<std::size_t>(box.previous)];
            pose.previousFrame = frameOf(view, box, box.previous, box.previousAge);
            pose.previousShare = 1.0f - ramp(box.age, 0.0f, BlendDuration);
        }
        view.creatures.setPose(mystery.body.get(), pose);
    }

    Vector3 coreOf(const FrameView &view, const scene::MysteryBox &box, const Matrix &world) {
        const auto &mystery = view.assets.mysteryBox(box.rarity);
        const Model &model = mystery.body.get().model;
        const Vector3 rest = model.bindPose[mystery.core].translation;
        return Vector3Transform(Vector3Transform(rest, model.meshes[0].boneMatrices[mystery.core]), world);
    }

    Vector3 giftPlace(const FrameView &view, const scene::MysteryBox &box, const Matrix &world, const std::size_t gift, const float age) {
        const auto &animation = animationOf(view, box, BoxClip::Give);
        const int bone = view.assets.mysteryBox(box.rarity).gift;
        const auto at = [&](const float time) {
            const float frame = std::clamp(time * FramesPerSecond, 0.0f, static_cast<float>(animation.frameCount - 1));
            const int first = static_cast<int>(frame), second = std::min(first + 1, animation.frameCount - 1);
            return Vector3Transform(Vector3Lerp(animation.framePoses[first][bone].translation,
                                                animation.framePoses[second][bone].translation,
                                                frame - static_cast<float>(first)), world);
        };
        Vector3 place = at(age);
        if (const auto motion = view.scene.motions().find(box.opener.value_or(0)); motion != view.scene.motions().end()) {
            const Vector3 feet = motion->second.current;
            const Vector3 hands{feet.x, view.terrain.heightAt(feet.x, feet.z) + 0.24f, feet.z};
            place = Vector3Add(place, Vector3Scale(Vector3Subtract(hands, at(CaughtAt)), ramp(age, 0.45f, CaughtAt)));
        }
        if (box.gifts.size() > 1) {
            const float side = std::sin(static_cast<float>(gift) * 2.4f + 0.6f) * 0.15f * wave(age, 0.42f, 0.7f, 0.7f, CaughtAt);
            const float angle = box.facing * DEG2RAD;
            place = Vector3Add(place, {std::cos(angle) * side, 0.0f, -std::sin(angle) * side});
        }
        return place;
    }
}
