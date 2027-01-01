#include "zioop/gui/render/harvest/harvest_furniture.hpp"

#include <raymath.h>

#include "zioop/gui/render/placement.hpp"

import std;

namespace gui::render {
    namespace {
        std::vector<world::Splash> SplashesOf(const FrameView &view, const HarvestPlace &place) {
            std::vector<world::Splash> splashes;
            const auto &flasks = place.spot.items[MAGIC_WATER];
            for (std::size_t slot = 0; slot < std::min(flasks.size(), world::Water::MaxSplashes); ++slot) {
                const auto &flask = flasks[slot];
                const auto anchor = AnchorOnSpot(place, slot, view.elapsed);
                if (!flask.visible() || !anchor) {
                    continue;
                }
                const bool leaving = flask.leaving >= 0.0f;
                const float age = leaving ? flask.leaving : flask.age;
                const float strength = leaving ? 1.0f - std::min(flask.leaving / scene::HarvestItem::LeaveTime, 1.0f) : 1.0f;
                if (age < 4.0f && strength > 0.0f) {
                    splashes.push_back({
                        .position = {anchor->position.x / PROP_SCALE, anchor->position.z / PROP_SCALE},
                        .age = age,
                        .strength = strength
                    });
                }
            }
            return splashes;
        }

        void DrawSpring(const FrameView &view, const HarvestPlace &place, const Model &model, const Matrix &transform,
                        const std::span<const float> emissive, const float glow) {
            for (int i = 0; i < model.meshCount; ++i) {
                const int index = model.meshMaterial[i];
                if (static_cast<std::size_t>(index) < emissive.size() && emissive[index] > 0.0f) {
                    view.water.draw(model.meshes[i], model.materials[index], MatrixMultiply(model.transform, transform),
                                    place.angle, glow, SplashesOf(view, place));
                } else {
                    Model part = model;
                    part.meshCount = 1;
                    part.meshes = &model.meshes[i];
                    part.meshMaterial = &model.meshMaterial[i];
                    view.lighting.drawModel(part, transform);
                }
            }
        }
    }

    void DrawHarvestFurniture(const FrameView &view, const HarvestPlace &place, const float night) {
        assets::HarvestProp prop = assets::HarvestProp::Table;
        float emissive = 0.0f;
        const float full = place.spot.count(place.spot.kind) > 0 ? 1.0f : 0.35f;
        switch (place.spot.kind) {
            case APPLE:
                prop = static_cast<assets::HarvestProp>(std::to_underlying(assets::HarvestProp::AppleTree1) + place.tree);
                break;
            case MAGIC_WATER:
                prop = assets::HarvestProp::Spring;
                emissive = (0.03f + 0.27f * night) * full;
                break;
            case MEAT:
                prop = assets::HarvestProp::Spit;
                emissive = 0.45f + 0.15f * std::sin(view.elapsed * 3.1f + place.angle) + 0.2f * night;
                break;
            default: break;
        }
        const auto &model = view.assets.harvest(prop);
        const bool shadows = view.lighting.pass() == Lighting::Pass::Shadow;
        const float distance = shadows
                                   ? std::numeric_limits<float>::max()
                                   : Vector3Distance(place.base, view.camera.position);
        const Matrix transform = PlacementTransform(place.base, place.angle * RAD2DEG, PROP_SCALE * Pop(place.spot.growth));
        if (place.spot.kind == MAGIC_WATER && !shadows) {
            DrawSpring(view, place, model.at(distance), transform, model.emissive, emissive);
            return;
        }
        view.lighting.drawModel(model.at(distance), transform, WHITE, model.emissive, emissive);
    }
}
