#include "zioop/gui/render/harvest/harvest_glow.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/harvest/harvest_place.hpp"
#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        struct Ember {
            Vector3 position;
            Color color;
            float strength;
        };

        void drawSpray(const FrameView &view, const HarvestPlace &place, const Color color) {
            constexpr int drops = 14;
            if (Vector3Distance(place.base, view.camera.position) > 5.0f || place.spot.growth < 1.0f) {
                return;
            }
            for (int k = 0; k < drops; ++k) {
                const float rhythm = 1.6f + 0.9f * world::hash01(place.x * 31 + k, place.z, 951);
                const float beat = view.elapsed * rhythm + world::hash01(place.x * 31 + k, place.z, 952);
                const int jump = static_cast<int>(std::fmod(beat, 4096.0f));
                const auto random = [&](const unsigned salt) { return world::hash01(k * 61 + place.x, jump + place.z * 7, salt); };

                const float t = std::fmod(beat, 1.0f) / rhythm;
                const float rise = 0.75f + 0.85f * random(953);
                const float height = rise * t - 0.5f * world::Water::Gravity * t * t;
                if (height < 0.0f) {
                    continue;
                }
                const auto [x, z] = world::Water::Impacts[k % 2 == 0 ? 0 : 1 + k / 2 % 2];
                const Vector3 away = around(random(954) * 2.0f * PI, 0.05f + (0.15f + 0.35f * random(955)) * t, 0.0f);
                const Vector3 local{x + away.x, world::Water::Level + height, z + away.z};
                DrawBillboard(view.camera, view.assets.glow(),
                              Vector3Add(place.base, Vector3Scale(turnAround(local, place.angle), PropScale)),
                              0.0045f + 0.0045f * random(956), color);
            }
        }

        std::optional<Ember> glowOf(const HarvestPlace &place, const float time) {
            const float full = (place.spot.count(std::max(place.spot.kind, 0)) > 0 ? 1.0f : 0.35f) * place.spot.growth;
            const float beat = time * 1.3f + place.angle;
            if (place.spot.kind == MagicWater) {
                return Ember{Vector3Add(place.base, {0.0f, 0.05f, 0.0f}), {70, 180, 255, 255}, full * (0.88f + 0.12f * std::sin(beat))};
            }
            if (place.spot.kind == Meat) {
                return Ember{Vector3Add(place.base, {0.0f, 0.04f, 0.0f}), {255, 110, 35, 255}, full * (0.85f + 0.15f * std::sin(beat * 3.7f))};
            }
            return std::nullopt;
        }

        void drawSparks(const FrameView &view, const HarvestPlace &place, const Ember &ember, const float night) {
            const Vector3 position = ember.position;
            const bool water = place.spot.kind == MagicWater;
            const int seedX = place.x * 31 + 7, seedZ = place.z * 17 + 3;
            for (int k = 0; k < 5; ++k) {
                const float offset = world::hash01(seedX + k, seedZ, 911);
                const float around = world::hash01(seedX + k, seedZ, 912) * 2.0f * PI + view.elapsed * 0.4f;
                const float life = std::fmod(view.elapsed * (0.22f + 0.2f * offset) + offset, 1.0f);
                const float reach = (water ? 0.10f : 0.05f) * (0.4f + 0.6f * offset);
                const Vector3 spark{
                    position.x + std::cos(around) * reach,
                    position.y + life * (water ? 0.30f : 0.26f),
                    position.z + std::sin(around) * reach
                };
                DrawBillboard(view.camera, view.assets.glow(), spark, water ? 0.026f : 0.018f,
                              Fade(water ? Color{190, 240, 255, 255} : Color{255, 170, 70, 255},
                                   std::sin(life * PI) * ember.strength * (0.35f + 0.6f * night)));
            }
        }
    }

    void drawHarvestGlow(const FrameView &view, const float night) {
        const Texture2D glow = view.assets.glow();
        const AdditiveScope additive;

        forEachHarvestPlace(view, [&](const HarvestPlace &place) {
            const auto ember = glowOf(place, view.elapsed);
            if (!ember) {
                return;
            }
            const auto &[position, color, strength] = *ember;
            const bool water = place.spot.kind == MagicWater;
            const float power = strength * (water ? 0.10f + 0.50f * night : 0.18f + 0.40f * night);
            const float size = water ? 0.75f : 0.5f;
            const Vector3 toCamera = Vector3Subtract(view.camera.position, position);
            const float forward = std::min(size * 0.55f / std::max(Vector3Length(toCamera), 0.001f), 0.6f);
            DrawBillboard(view.camera, glow, Vector3Add(position, Vector3Scale(toCamera, forward)), size * (1.0f - forward),
                          Fade(color, power));

            if (water) {
                drawSpray(view, place, Fade({215, 240, 255, 255}, 0.85f - 0.45f * night));
            }

            drawSparks(view, place, *ember, night);
        });
    }

    void collectHarvestLights(const FrameView &view, const float night, std::vector<PointLight> &lights) {
        if (night < 0.05f) {
            return;
        }

        constexpr std::size_t maxLamps = 24;
        std::vector<std::pair<float, PointLight>> lamps;
        forEachHarvestPlace(view, [&](const HarvestPlace &place) {
            if (const auto ember = glowOf(place, view.elapsed)) {
                lamps.emplace_back(Vector3Distance(ember->position, view.camera.position), PointLight{
                    .position = Vector3Add(ember->position, {0.0f, 0.12f, 0.0f}),
                    .color = colorVector(ember->color, 1.3f * night * ember->strength),
                    .radius = 1.3f
                });
            }
        });
        std::ranges::sort(lamps, {}, &std::pair<float, PointLight>::first);
        const float limit = lamps.size() > maxLamps ? lamps[maxLamps].first : std::numeric_limits<float>::max();
        for (auto &[distance, lamp]: lamps | std::views::take(maxLamps)) {
            lamp.color = Vector3Scale(lamp.color, std::clamp((limit - distance) / 0.8f, 0.0f, 1.0f));
            lights.push_back(lamp);
        }
    }
}
