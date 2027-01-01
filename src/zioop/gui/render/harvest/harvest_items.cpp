#include "zioop/gui/render/harvest/harvest_items.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        float ItemScale(const scene::HarvestItem &item) {
            return Pop(item.age / scene::HarvestItem::GrowTime);
        }

        void DrawItem(const FrameView &view, const int type, const scene::HarvestItem &item, const ItemAnchor &anchor,
                      const float angle, const float growth, const float size) {
            const auto *model = view.assets.resource(type);
            if (model == nullptr) {
                return;
            }

            float scale = model->scale * size * growth * ItemScale(item);
            Vector3 position = anchor.position;
            if (anchor.hanging) {
                position.y -= model->height * scale;
            }
            if (item.leaving >= 0.0f) {
                const float t = std::min(item.leaving / scene::HarvestItem::LeaveTime, 1.0f);
                const auto &motions = view.scene.motions();
                const auto taker = item.taker ? motions.find(*item.taker) : motions.end();
                if (taker != motions.end()) {
                    Vector3 mouth = taker->second.current;
                    mouth.y = view.terrain.heightAt(mouth.x, mouth.z) + taker->second.body->height * 0.55f;
                    position = Vector3Lerp(position, mouth, t * t * (3.0f - 2.0f * t));
                    position.y += 0.5f * t * (1.0f - t);
                    scale *= 1.0f - 0.8f * t * t;
                } else {
                    position.y += 0.06f * t;
                    scale *= 1.0f - t * t;
                }
            }
            if (scale <= 0.0001f) {
                return;
            }

            const float height = model->height * scale;
            const bool highlight = view.lighting.pass() == Lighting::Pass::Color && type == MAGIC_WATER;
            if (highlight) {
                const float phase = std::fmod(view.elapsed * 0.45f + angle, 1.0f);
                view.lighting.setWaterHighlight({position.y + (1.3f * phase - 0.15f) * height, 8.0f / height});
            }
            position.y -= model->minY * scale;
            view.lighting.drawModel(model->resource->model, PlacementTransform(position, angle * RAD2DEG, scale));
            if (highlight) {
                view.lighting.setWaterHighlight({});
            }
        }
    }

    void DrawHarvestItems(const FrameView &view, const HarvestPlace &place, const int type) {
        const auto &items = place.spot.items[type];
        if (std::ranges::none_of(items, &scene::HarvestItem::visible)) {
            return;
        }

        const bool atHome = type == place.spot.kind;
        const float growth = place.spot.growth;
        Vector3 support{};
        float supportTop = 0.0f;
        if (!atHome) {
            const int first = static_cast<int>(world::hash01(place.x, place.z, 923) * 4.0f);
            const float side = static_cast<float>((first + type) % 4) * PI / 2.0f;
            support = Vector3Add(place.base, Around(side, 0.25f, 0.0f));
            support.y = view.terrain.heightAt(support.x, support.z) - 0.004f;

            float shown = 0.0f;
            for (const auto &item: items) {
                if (item.visible()) {
                    const float leaving = std::max(item.leaving, 0.0f) / scene::HarvestItem::LeaveTime;
                    shown = std::max(shown, std::min(1.0f, item.age * 3.0f) * (1.0f - leaving * leaving));
                }
            }
            const bool wood = type == APPLE || type == CAKE;
            const auto &prop = view.assets.harvest(wood ? assets::HarvestProp::Log : assets::HarvestProp::Stone);
            view.lighting.drawModel(
                prop.model, PlacementTransform(support, (place.angle + static_cast<float>(type)) * RAD2DEG,
                                               PROP_SCALE * growth * shown));
            supportTop = (wood ? 0.030f : 0.027f) * growth;
        }

        for (std::size_t slot = 0; slot < items.size(); ++slot) {
            if (!items[slot].visible()) {
                continue;
            }
            const float angle = world::hash01(place.x * 13 + static_cast<int>(slot), place.z, 930u + static_cast<unsigned>(type)) * 2.0f * PI;
            float size = 0.92f + 0.16f * world::hash01(place.x, place.z * 13 + static_cast<int>(slot), 940u + static_cast<unsigned>(type));

            ItemAnchor anchor;
            if (atHome) {
                if (const auto found = AnchorOnSpot(place, slot, view.elapsed)) {
                    anchor = *found;
                    size *= type == MAGIC_WATER ? 0.75f : 1.0f;
                    anchor.position = Vector3Add(place.base, Vector3Scale(TurnAround(anchor.position, place.angle), growth));
                } else {
                    anchor.position = Vector3Add(place.base, Around(static_cast<float>(slot) * 2.4f, 0.20f, 0.0f));
                    anchor.position.y = view.terrain.heightAt(anchor.position.x, anchor.position.z);
                }
            } else if (slot < 3) {
                anchor.position = Vector3Add(support, Around(static_cast<float>(slot) * 2.09f + place.angle, 0.030f, supportTop));
            } else {
                anchor.position = Vector3Add(support, Around(static_cast<float>(slot) * 2.4f, 0.085f, 0.0f));
                anchor.position.y = view.terrain.heightAt(anchor.position.x, anchor.position.z);
            }
            DrawItem(view, type, items[slot], anchor, angle, growth, size);
        }
    }
}
