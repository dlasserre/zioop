#include "zioop/gui/render/resource_renderer.hpp"

#include "zioop/gui/render/placement.hpp"

#include <raymath.h>
#include <rlgl.h>

import std;
import zioop.core.types;


namespace gui::render {
    namespace {
        using assets::HarvestProp;
        using scene::HarvestItem;
        using scene::HarvestSpot;

        constexpr int Apple = std::to_underlying(core::Type::APPLE);
        constexpr int Cake = std::to_underlying(core::Type::CAKE);
        constexpr int Meat = std::to_underlying(core::Type::MEAT);
        constexpr int Water = std::to_underlying(core::Type::MAGIC_WATER);

        constexpr float PropScale = 0.1f; // The spots are modelled ten times too big.

        // Where the apples hang on each tree, measured on the models. The first ones are high, to be seen from everywhere.
        constexpr std::array<std::array<Vector3, 8>, 3> Branches{{
            {{
                {0.074f, 0.389f, -0.025f}, {-0.104f, 0.387f, 0.014f}, {-0.033f, 0.326f, -0.111f}, {0.016f, 0.351f, 0.132f},
                {0.140f, 0.277f, 0.107f}, {-0.142f, 0.278f, -0.091f}, {0.047f, 0.366f, -0.088f}, {-0.043f, 0.418f, 0.064f}
            }},
            {{
                {0.061f, 0.373f, -0.018f}, {-0.097f, 0.379f, 0.016f}, {-0.044f, 0.331f, -0.134f}, {0.016f, 0.357f, 0.154f},
                {0.112f, 0.281f, 0.089f}, {-0.134f, 0.278f, -0.082f}, {0.042f, 0.359f, -0.078f}, {-0.041f, 0.408f, 0.062f}
            }},
            {{
                {0.058f, 0.383f, -0.023f}, {-0.101f, 0.380f, 0.011f}, {-0.055f, 0.337f, -0.148f}, {0.004f, 0.346f, 0.109f},
                {0.123f, 0.281f, 0.101f}, {-0.122f, 0.285f, -0.074f}, {0.041f, 0.373f, -0.094f}, {-0.042f, 0.395f, 0.048f}
            }}
        }};

        struct Place {
            const HarvestSpot &spot;
            int x;
            int z;
            Vector3 base;
            float angle; // Radians.
            std::size_t tree;
        };

        struct Anchor {
            Vector3 position;
            bool hanging{false}; // The item hangs from this point instead of standing on it.
        };

        struct Ember {
            Vector3 position;
            Color color;
            float strength;
        };

        Vector3 ColorNormalize3(const Color color) {
            return {
                static_cast<float>(color.r) / 255.0f, static_cast<float>(color.g) / 255.0f,
                static_cast<float>(color.b) / 255.0f
            };
        }

        void ForEachSpot(const FrameView &view, const std::invocable<const Place &> auto &visit) {
            const auto &harvest = view.scene.harvest();
            for (std::size_t cell = 0; cell < harvest.spots().size(); ++cell) {
                const int x = static_cast<int>(cell % harvest.width());
                const int z = static_cast<int>(cell / harvest.width());
                const Vector3 center{static_cast<float>(x) * zioop::CELL_SIZE, 0.0f, static_cast<float>(z) * zioop::CELL_SIZE};
                visit(Place{
                    .spot = harvest.spots()[cell],
                    .x = x,
                    .z = z,
                    .base = {center.x, view.terrain.heightAt(center.x, center.z) - 0.008f, center.z},
                    .angle = hash01(x, z, 921) * 2.0f * PI,
                    .tree = static_cast<std::size_t>(hash01(x, z, 922) * 3.0f) % 3
                });
            }
        }

        // Goes a little too far, then settles, like something that pops out of the ground.
        float Pop(const float t) {
            const float u = std::clamp(t, 0.0f, 1.0f) - 1.0f;
            return 1.0f + 2.4f * u * u * u + 1.4f * u * u;
        }

        Vector3 Turn(const Vector3 local, const float angle) {
            return Vector3RotateByAxisAngle(local, {0.0f, 1.0f, 0.0f}, angle);
        }

        Vector3 OnCircle(const float angle, const float radius, const float height) {
            return {std::cos(angle) * radius, height, std::sin(angle) * radius};
        }

        // Place of an item on the spot made for it, in cell units.
        std::optional<Anchor> AnchorOnSpot(const Place &place, const std::size_t slot, const float time) {
            const float side = slot % 2 == 0 ? -1.0f : 1.0f;
            switch (place.spot.kind) {
                case Apple:
                    if (slot < Branches[place.tree].size()) {
                        return Anchor{Branches[place.tree][slot], true};
                    }
                    break;
                case Water:
                    if (slot < 4) {
                        const float phase = static_cast<float>(slot) * 1.9f + place.angle;
                        const float turn = static_cast<float>(slot) * PI / 2.0f + 0.15f * std::sin(time * 0.5f + phase);
                        return Anchor{OnCircle(turn, 0.068f, 0.012f + 0.005f * std::sin(time * 1.7f + phase))};
                    }
                    break;
                case Meat:
                    if (slot < 4) {
                        return Anchor{{-0.09f + 0.06f * static_cast<float>(slot), 0.163f, 0.0f}, true};
                    }
                    break;
                case Cake:
                    if (slot < 4) {
                        return Anchor{{0.042f * side, 0.108f, slot < 2 ? -0.042f : 0.042f}};
                    }
                    break;
                default: break;
            }
            return std::nullopt;
        }

        float ItemScale(const HarvestItem &item) {
            return Pop(item.age / HarvestItem::GrowTime);
        }

        void DrawItem(const FrameView &view, const int type, const HarvestItem &item, const Anchor &anchor,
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
                const float t = std::min(item.leaving / HarvestItem::LeaveTime, 1.0f);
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
            const bool highlight = view.lighting.pass() == Lighting::Pass::Color && type == Water;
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

        // The items that do not suit the spot wait beside it, on a log or on a flat stone.
        void DrawItems(const FrameView &view, const Place &place, const int type) {
            const auto &items = place.spot.items[type];
            if (std::ranges::none_of(items, &HarvestItem::visible)) {
                return;
            }

            const bool atHome = type == place.spot.kind;
            const float growth = place.spot.growth;
            Vector3 support{};
            float supportTop = 0.0f;
            if (!atHome) {
                const int first = static_cast<int>(hash01(place.x, place.z, 923) * 4.0f);
                const float side = static_cast<float>((first + type) % 4) * PI / 2.0f;
                support = Vector3Add(place.base, OnCircle(side, 0.25f, 0.0f));
                support.y = view.terrain.heightAt(support.x, support.z) - 0.004f;

                float shown = 0.0f;
                for (const auto &item: items) {
                    if (item.visible()) {
                        const float leaving = std::max(item.leaving, 0.0f) / HarvestItem::LeaveTime;
                        shown = std::max(shown, std::min(1.0f, item.age * 3.0f) * (1.0f - leaving * leaving));
                    }
                }
                const bool wood = type == Apple || type == Cake;
                const auto &prop = view.assets.harvest(wood ? HarvestProp::Log : HarvestProp::Stone);
                view.lighting.drawModel(
                    prop.model, PlacementTransform(support, (place.angle + static_cast<float>(type)) * RAD2DEG,
                                                   PropScale * growth * shown));
                supportTop = (wood ? 0.030f : 0.027f) * growth;
            }

            for (std::size_t slot = 0; slot < items.size(); ++slot) {
                if (!items[slot].visible()) {
                    continue;
                }
                const float angle = hash01(place.x * 13 + static_cast<int>(slot), place.z, 930u + static_cast<unsigned>(type)) * 2.0f * PI;
                float size = 0.92f + 0.16f * hash01(place.x, place.z * 13 + static_cast<int>(slot), 940u + static_cast<unsigned>(type));

                Anchor anchor;
                if (atHome) {
                    if (const auto found = AnchorOnSpot(place, slot, view.elapsed)) {
                        anchor = *found;
                        size *= type == Water ? 0.75f : 1.0f;
                        anchor.position = Vector3Add(place.base, Vector3Scale(Turn(anchor.position, place.angle), growth));
                    } else {
                        // More than the spot can carry: the rest lies around it.
                        anchor.position = Vector3Add(place.base, OnCircle(static_cast<float>(slot) * 2.4f, 0.20f, 0.0f));
                        anchor.position.y = view.terrain.heightAt(anchor.position.x, anchor.position.z);
                    }
                } else if (slot < 3) {
                    anchor.position = Vector3Add(support, OnCircle(static_cast<float>(slot) * 2.09f + place.angle, 0.030f, supportTop));
                } else {
                    anchor.position = Vector3Add(support, OnCircle(static_cast<float>(slot) * 2.4f, 0.085f, 0.0f));
                    anchor.position.y = view.terrain.heightAt(anchor.position.x, anchor.position.z);
                }
                DrawItem(view, type, items[slot], anchor, angle, growth, size);
            }
        }

        // The flasks that land in the basin or leave it send a ring over the water.
        std::vector<Splash> SplashesOf(const FrameView &view, const Place &place) {
            std::vector<Splash> splashes;
            const auto &flasks = place.spot.items[Water];
            for (std::size_t slot = 0; slot < std::min(flasks.size(), gui::Water::MaxSplashes); ++slot) {
                const auto &flask = flasks[slot];
                const auto anchor = AnchorOnSpot(place, slot, view.elapsed);
                if (!flask.visible() || !anchor) {
                    continue;
                }
                const bool leaving = flask.leaving >= 0.0f;
                const float age = leaving ? flask.leaving : flask.age;
                const float strength = leaving ? 1.0f - std::min(flask.leaving / HarvestItem::LeaveTime, 1.0f) : 1.0f;
                if (age < 4.0f && strength > 0.0f) {
                    splashes.push_back({
                        .position = {anchor->position.x / PropScale, anchor->position.z / PropScale},
                        .age = age,
                        .strength = strength
                    });
                }
            }
            return splashes;
        }

        // The stones of the spring follow the usual path, only its water has its own shader.
        void DrawSpring(const FrameView &view, const Place &place, const Model &model, const Matrix &transform,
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

        void DrawFurniture(const FrameView &view, const Place &place, const float night) {
            HarvestProp prop = HarvestProp::Table;
            float emissive = 0.0f;
            const float full = place.spot.count(place.spot.kind) > 0 ? 1.0f : 0.35f;
            switch (place.spot.kind) {
                case Apple:
                    prop = static_cast<HarvestProp>(std::to_underlying(HarvestProp::AppleTree1) + place.tree);
                    break;
                case Water:
                    prop = HarvestProp::Spring;
                    emissive = (0.03f + 0.27f * night) * full;
                    break;
                case Meat:
                    prop = HarvestProp::Spit;
                    emissive = 0.45f + 0.15f * std::sin(view.elapsed * 3.1f + place.angle) + 0.2f * night;
                    break;
                default: break;
            }
            const auto &model = view.assets.harvest(prop);
            const bool shadows = view.lighting.pass() == Lighting::Pass::Shadow;
            const float distance = shadows
                                       ? std::numeric_limits<float>::max()
                                       : Vector3Distance(place.base, view.camera.position);
            const Matrix transform = PlacementTransform(place.base, place.angle * RAD2DEG, PropScale * Pop(place.spot.growth));
            if (place.spot.kind == Water && !shadows) {
                DrawSpring(view, place, model.at(distance), transform, model.emissive, emissive);
                return;
            }
            view.lighting.drawModel(model.at(distance), transform, WHITE, model.emissive, emissive);
        }

        // Drops thrown up where the streams hit the basin. They only follow gravity: position = speed * t - g * t * t / 2.
        void DrawSpray(const FrameView &view, const Place &place, const Color color) {
            constexpr int Drops = 14;
            if (Vector3Distance(place.base, view.camera.position) > 5.0f || place.spot.growth < 1.0f) {
                return;
            }
            for (int k = 0; k < Drops; ++k) {
                const float rhythm = 1.6f + 0.9f * hash01(place.x * 31 + k, place.z, 951);
                const float beat = view.elapsed * rhythm + hash01(place.x * 31 + k, place.z, 952);
                const int jump = static_cast<int>(std::fmod(beat, 4096.0f)); // Every jump is different.
                const auto random = [&](const unsigned salt) { return hash01(k * 61 + place.x, jump + place.z * 7, salt); };

                const float t = std::fmod(beat, 1.0f) / rhythm;
                const float rise = 0.75f + 0.85f * random(953);
                const float height = rise * t - 0.5f * gui::Water::Gravity * t * t;
                if (height < 0.0f) {
                    continue; // Back in the water until the next jump.
                }
                const auto [x, z] = gui::Water::Impacts[k % 2 == 0 ? 0 : 1 + k / 2 % 2];
                const Vector3 away = OnCircle(random(954) * 2.0f * PI, 0.05f + (0.15f + 0.35f * random(955)) * t, 0.0f);
                const Vector3 local{x + away.x, gui::Water::Level + height, z + away.z};
                DrawBillboard(view.camera, view.assets.glow(),
                              Vector3Add(place.base, Vector3Scale(Turn(local, place.angle), PropScale)),
                              0.0045f + 0.0045f * random(956), color);
            }
        }

        std::optional<Ember> GlowOf(const Place &place, const float time) {
            const float full = (place.spot.count(std::max(place.spot.kind, 0)) > 0 ? 1.0f : 0.35f) * place.spot.growth;
            const float beat = time * 1.3f + place.angle;
            if (place.spot.kind == Water) {
                return Ember{Vector3Add(place.base, {0.0f, 0.05f, 0.0f}), {70, 180, 255, 255}, full * (0.88f + 0.12f * std::sin(beat))};
            }
            if (place.spot.kind == Meat) {
                return Ember{Vector3Add(place.base, {0.0f, 0.04f, 0.0f}), {255, 110, 35, 255}, full * (0.85f + 0.15f * std::sin(beat * 3.7f))};
            }
            return std::nullopt;
        }
    }

    void DrawGiftFlights(const FrameView &view) {
        for (const auto &gift: view.scene.gifts()) {
            const Texture2D icon = view.assets.inventoryIcon(gift.resource);
            if (!icon.id) {
                continue;
            }

            const auto &receiver = view.scene.motions().at(gift.targetId);
            const auto &target = receiver.current;
            const float t = gift.age / scene::GiftFlight::Duration;
            auto position = Vector3Lerp(gift.from, target, t);
            position.y = view.terrain.heightAt(position.x, position.z) + receiver.body->height
                         + 0.08f + 0.45f * (4.0f * t * (1.0f - t));
            const float opacity = std::clamp((1.0f - t) * 5.0f, 0.0f, 1.0f);
            DrawBillboard(view.camera, icon, position, 0.22f, Fade(WHITE, opacity));
        }
    }

    void DrawResources(const FrameView &view, const float night) {
        const bool shadows = view.lighting.pass() == Lighting::Pass::Shadow;
        if (!shadows) {
            view.water.prepare(view.lighting, view.elapsed);
        }
        ForEachSpot(view, [&](const Place &place) {
            if (!view.lighting.sees(Vector3Add(place.base, {0.0f, 0.25f, 0.0f}), 0.65f)) {
                return;
            }
            if (place.spot.kind >= 0) {
                DrawFurniture(view, place, night);
            }
            if (shadows && Vector3Distance(place.base, view.camera.position) > 7.0f) {
                return; // Too far to notice the shadow of an apple.
            }
            for (int type = 0; type < static_cast<int>(HarvestSpot::Types); ++type) {
                DrawItems(view, place, type);
            }
        });
    }

    void DrawHarvestGlow(const FrameView &view, const float night) {
        const Texture2D glow = view.assets.glow();
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ADDITIVE);

        ForEachSpot(view, [&](const Place &place) {
            const auto ember = GlowOf(place, view.elapsed);
            if (!ember) {
                return;
            }
            const auto &[position, color, strength] = *ember;
            const bool water = place.spot.kind == Water;
            const float power = strength * (water ? 0.10f + 0.50f * night : 0.18f + 0.40f * night);
            // The halo is a flat picture: brought closer to the camera, it no longer cuts the water in a straight line.
            const float size = water ? 0.75f : 0.5f;
            const Vector3 toCamera = Vector3Subtract(view.camera.position, position);
            const float forward = std::min(size * 0.55f / std::max(Vector3Length(toCamera), 0.001f), 0.6f);
            DrawBillboard(view.camera, glow, Vector3Add(position, Vector3Scale(toCamera, forward)), size * (1.0f - forward),
                          Fade(color, power));

            if (water) {
                DrawSpray(view, place, Fade({215, 240, 255, 255}, 0.85f - 0.45f * night));
            }

            // Sparkles above the spring, small embers above the fire.
            const int seedX = place.x * 31 + 7, seedZ = place.z * 17 + 3;
            for (int k = 0; k < 5; ++k) {
                const float offset = hash01(seedX + k, seedZ, 911);
                const float around = hash01(seedX + k, seedZ, 912) * 2.0f * PI + view.elapsed * 0.4f;
                const float life = std::fmod(view.elapsed * (0.22f + 0.2f * offset) + offset, 1.0f);
                const float reach = (water ? 0.10f : 0.05f) * (0.4f + 0.6f * offset);
                const Vector3 spark{
                    position.x + std::cos(around) * reach,
                    position.y + life * (water ? 0.30f : 0.26f),
                    position.z + std::sin(around) * reach
                };
                DrawBillboard(view.camera, glow, spark, water ? 0.026f : 0.018f,
                              Fade(water ? Color{190, 240, 255, 255} : Color{255, 170, 70, 255},
                                   std::sin(life * PI) * strength * (0.35f + 0.6f * night)));
            }
        });

        EndBlendMode();
        rlEnableDepthMask();
    }

    void CollectHarvestLights(const FrameView &view, const float night, std::vector<PointLight> &lights) {
        if (night < 0.05f) {
            return;
        }

        // Only the closest spots get a real lamp. Each one fades out before another takes its place.
        constexpr std::size_t Lamps = 24;
        std::vector<std::pair<float, PointLight>> lamps;
        ForEachSpot(view, [&](const Place &place) {
            if (const auto ember = GlowOf(place, view.elapsed)) {
                const Vector3 color = ColorNormalize3(ember->color);
                lamps.emplace_back(Vector3Distance(ember->position, view.camera.position), PointLight{
                    .position = Vector3Add(ember->position, {0.0f, 0.12f, 0.0f}),
                    .color = Vector3Scale(color, 1.3f * night * ember->strength),
                    .radius = 1.3f
                });
            }
        });
        std::ranges::sort(lamps, {}, &std::pair<float, PointLight>::first);
        const float limit = lamps.size() > Lamps ? lamps[Lamps].first : std::numeric_limits<float>::max();
        for (auto &[distance, lamp]: lamps | std::views::take(Lamps)) {
            lamp.color = Vector3Scale(lamp.color, std::clamp((limit - distance) / 0.8f, 0.0f, 1.0f));
            lights.push_back(lamp);
        }
    }
}
