#include "zioop/gui/render/harvest/harvest_place.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr std::array<std::array<Vector3, 8>, 3> branches{{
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
    }

    void ForEachHarvestPlace(const FrameView &view, const std::function<void(const HarvestPlace &)> &visit) {
        const auto &harvest = view.scene.harvest();
        for (std::size_t cell = 0; cell < harvest.spots().size(); ++cell) {
            const int x = static_cast<int>(cell % harvest.width());
            const int z = static_cast<int>(cell / harvest.width());
            const Vector3 center{static_cast<float>(x) * zioop::CELL_SIZE, 0.0f, static_cast<float>(z) * zioop::CELL_SIZE};
            visit(HarvestPlace{
                .spot = harvest.spots()[cell],
                .x = x,
                .z = z,
                .base = {center.x, view.terrain.heightAt(center.x, center.z) - 0.008f, center.z},
                .angle = world::hash01(x, z, 921) * 2.0f * PI,
                .tree = static_cast<std::size_t>(world::hash01(x, z, 922) * 3.0f) % 3
            });
        }
    }

    float Pop(const float t) {
        const float u = std::clamp(t, 0.0f, 1.0f) - 1.0f;
        return 1.0f + 2.4f * u * u * u + 1.4f * u * u;
    }

    Vector3 TurnAround(const Vector3 local, const float angle) {
        return Vector3RotateByAxisAngle(local, {0.0f, 1.0f, 0.0f}, angle);
    }

    std::optional<ItemAnchor> AnchorOnSpot(const HarvestPlace &place, const std::size_t slot, const float time) {
        const float side = slot % 2 == 0 ? -1.0f : 1.0f;
        switch (place.spot.kind) {
            case APPLE:
                if (slot < branches[place.tree].size()) {
                    return ItemAnchor{branches[place.tree][slot], true};
                }
                break;
            case MAGIC_WATER:
                if (slot < 4) {
                    const float phase = static_cast<float>(slot) * 1.9f + place.angle;
                    const float turn = static_cast<float>(slot) * PI / 2.0f + 0.15f * std::sin(time * 0.5f + phase);
                    return ItemAnchor{Around(turn, 0.068f, 0.012f + 0.005f * std::sin(time * 1.7f + phase))};
                }
                break;
            case MEAT:
                if (slot < 4) {
                    return ItemAnchor{{-0.09f + 0.06f * static_cast<float>(slot), 0.163f, 0.0f}, true};
                }
                break;
            case CAKE:
                if (slot < 4) {
                    return ItemAnchor{{0.042f * side, 0.108f, slot < 2 ? -0.042f : 0.042f}};
                }
                break;
            default: break;
        }
        return std::nullopt;
    }
}
