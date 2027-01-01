#include "zioop/gui/world/trails/trail_effects.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/lightning.hpp"
#include "zioop/gui/world/noise.hpp"
#include "zioop/gui/render/effects/flame.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr int ROCK_LEVEL = 3;
        constexpr int ARCH_LEVEL = 4;
        constexpr int BLAZE_LEVEL = 4;

        constexpr Color EMBER{255, 165, 60, 255};
        constexpr Color MAGIC_BLUE{40, 215, 255, 255};
        constexpr Color MAGIC_VIOLET{175, 85, 255, 255};

        void drawFire(const std::span<const TrailStep> steps, const render::FrameView &view, const float night) {
            view.terrain.flames().begin(view.elapsed);
            for (const TrailStep &step: steps) {
                if (step.trace != TrailTrace::Fire || step.rest || step.age > 2.6f || (step.level == 1 && step.seed % 2 == 0)) {
                    continue;
                }
                for (int k = 0; k < (step.level + 1) / 2 + 1; ++k) {
                    const int seed = step.seed * 4 + k;
                    const auto roll = [&](const int number) { return hash01(seed, number, 1319); };
                    const float left = render::Wave(step.age, 0.05f * static_cast<float>(k), 0.25f, 0.4f + 0.8f * roll(0), 1.2f + 1.3f * roll(1));
                    if (left <= 0.02f) {
                        continue;
                    }
                    const Vector3 offset = render::Around(roll(2) * 2.0f * PI, step.size * step.grow(0.10f, 0.30f) * roll(3), 0.0f);
                    Vector3 foot = Vector3Add(step.place, offset);
                    foot.y -= 0.015f;
                    const bool blaze = step.level >= BLAZE_LEVEL && k == 0 && step.seed % (7 - step.level) == 0;
                    const float tall = step.size * step.grow(0.7f, blaze ? 3.0f : 1.6f) * (0.12f + 0.16f * roll(4)) * (0.45f + 0.55f * left);
                    render::DrawFlame(view, view.terrain.flames().torchFire(), foot, {0.0f, tall, 0.0f}, tall * (blaze ? 0.6f : 0.85f), seed, left);
                }
            }
            view.terrain.flames().end();

            const render::AdditiveScope additive;
            for (const TrailStep &step: steps) {
                for (int k = 0; step.trace == TrailTrace::Fire && !step.rest && k < step.level + 1; ++k) {
                    const auto roll = [&](const int number) { return hash01(step.seed * 8 + k, number, 1321); };
                    const float life = (step.age - 1.4f * roll(0)) / (0.9f + 0.8f * roll(1));
                    if (life <= 0.0f || life >= 1.0f) {
                        continue;
                    }
                    const float turn = step.age * 2.5f + 20.0f * roll(2);
                    const Vector3 ember = Vector3Add(step.place, {
                        step.grow(0.16f, 0.6f) * (roll(3) - 0.5f) + 0.04f * std::sin(turn), 0.03f + step.grow(0.35f, 1.1f) * life * step.size, step.grow(0.16f, 0.6f) * (roll(4) - 0.5f) + 0.04f * std::cos(turn * 0.8f)
                    });
                    render::DrawGlow(view, ember, 0.022f * (1.2f - 0.6f * life), EMBER, (1.0f - life) * (0.8f + 0.4f * night));
                }
            }
        }

        void drawDust(const std::span<const TrailStep> steps, const render::FrameView &view, const float night) {
            rlDrawRenderBatchActive();
            rlDisableDepthMask();
            BeginBlendMode(BLEND_ALPHA);
            for (const TrailStep &step: steps) {
                const bool fire = step.trace == TrailTrace::Fire;
                if (step.rest || (!fire && step.trace != TrailTrace::Earth)) {
                    continue;
                }
                for (int k = 0; k < 2; ++k) {
                    const auto roll = [&](const int number) { return hash01(step.seed * 2 + k, number, 1327); };
                    const float life = fire ? (step.age - 0.6f - 1.4f * roll(0)) / 2.0f : (step.age - 0.1f * roll(0)) / (0.7f + 0.6f * roll(1));
                    if (life <= 0.0f || life >= 1.0f || (fire && k > 0)) {
                        continue;
                    }
                    const Vector3 cloud = Vector3Add(step.place, {
                        0.40f * (roll(2) - 0.5f) * (0.5f + life), 0.05f + (fire ? 0.55f : 0.16f) * life, 0.40f * (roll(3) - 0.5f) * (0.5f + life)
                    });
                    const Color color = ColorBrightness(fire ? Color{92, 88, 88, 255} : Color{176, 142, 104, 255}, -0.75f * night);
                    render::DrawGlow(view, cloud, step.size * step.grow(0.6f, 1.6f) * (fire ? 0.12f + 0.24f * life : 0.16f + 0.34f * life), color,
                                     (fire ? 0.16f : 0.30f) * (1.0f - life) * std::min(life * 6.0f, 1.0f));
                }
            }
            EndBlendMode();
            rlEnableDepthMask();
        }

        void drawStorm(const std::span<const TrailStep> steps, const render::FrameView &view, const bool light) {
            const render::Lightning lightning(view, light);
            const int beat = static_cast<int>(view.elapsed * 12.0f);
            const auto onGround = [&](Vector3 place, const float up) {
                place.y = view.terrain.heightAt(place.x, place.z) + up;
                return place;
            };
            for (const TrailStep &step: steps) {
                if (step.trace != TrailTrace::Storm) {
                    continue;
                }
                const float left = 1.0f - render::Ramp(step.age, 0.3f, 2.8f);
                const auto roll = [&](const int number) { return hash01(step.seed + beat * 31, number, 1361); };
                const auto near = [&](const int number, const float reach, const float up) {
                    const Vector3 offset = render::Around(roll(number) * 2.0f * PI, step.size * step.grow(0.7f, 1.9f) * reach * (0.4f + 0.6f * roll(number + 1)), 0.0f);
                    return onGround(Vector3Add(step.place, offset), up);
                };
                const float width = step.size * step.grow(0.011f, 0.024f);
                if (roll(0) < 0.15f + 0.85f * left) {
                    lightning.arc(onGround(step.last, 0.035f), onGround(step.place, 0.035f), width * (0.6f + 0.7f * left), 0.75f, step.seed, left);
                }
                if (roll(1) < step.grow(0.12f, 0.50f) * left) {
                    lightning.arc(near(2, 0.10f, 0.02f), near(4, 0.30f, 0.03f + step.grow(0.08f, 0.30f) * roll(6)), width * 0.8f, step.grow(0.5f, 0.25f), step.seed + 17, 0.4f + 0.6f * left);
                }
                if (step.level >= ARCH_LEVEL && roll(11) < step.grow(-0.14f, 0.13f) * left) {
                    constexpr int parts = 5;
                    const Vector3 across = render::Around(roll(12) * 2.0f * PI, step.size * (0.25f + 0.20f * roll(13)), 0.0f);
                    const float tall = step.size * (0.30f + 0.45f * roll(14));
                    Vector3 last = onGround(Vector3Subtract(step.place, across), 0.0f);
                    for (int i = 1; i <= parts; ++i) {
                        const float part = static_cast<float>(i) / static_cast<float>(parts);
                        const Vector3 next = onGround(Vector3Add(step.place, Vector3Scale(across, 2.0f * part - 1.0f)), tall * std::sin(PI * part));
                        lightning.arc(last, next, width * 0.8f, 0.5f, step.seed + 29 * i, left);
                        last = next;
                    }
                    lightning.glow(last, 0.20f * step.size, render::Lightning::Cold, 0.9f * left);
                }
                if (roll(7) < step.grow(0.06f, 0.24f) * left) {
                    lightning.glow(near(8, 0.25f, 0.04f + 0.16f * roll(10)), 0.05f * step.size, render::Lightning::Core, 0.9f);
                }
            }
        }

        void drawSparks(const std::span<const TrailStep> steps, const render::FrameView &view) {
            for (const TrailStep &step: steps) {
                for (int k = 0; step.trace == TrailTrace::Light && !step.rest && k < 1 + step.level * 3 / 2; ++k) {
                    const auto roll = [&](const int number) { return hash01(step.seed * 8 + k, number, 1367); };
                    const float life = step.age / (2.0f + 1.9f * roll(0));
                    if (life >= 1.0f) {
                        continue;
                    }
                    const float wide = step.grow(0.18f, 0.65f);
                    const float turn = view.elapsed * 1.2f + 30.0f * roll(1);
                    const Vector3 place = Vector3Add(step.place, {
                        wide * (roll(2) - 0.5f) + 0.05f * std::sin(turn), 0.03f + step.age * step.grow(0.6f, 2.0f) * (0.10f + 0.14f * roll(3)), wide * (roll(4) - 0.5f) + 0.05f * std::cos(turn)
                    });
                    const Color color = roll(5) < 0.25f ? MAGIC_VIOLET : MAGIC_BLUE;
                    const float light = (1.0f - life) * std::min(step.age * 5.0f, 1.0f);
                    const float size = std::max(0.011f, Vector3Distance(view.camera.position, place) * 0.0036f);
                    render::DrawGlow(view, place, size * 6.0f, color, 0.40f * light);
                    render::DrawGlow(view, place, size * 2.2f, color, light);
                    render::DrawGlow(view, place, size, WHITE, light);
                }
            }
        }
    }

    void drawTrailRocks(const std::span<const TrailStep> steps, const render::FrameView &view) {
        for (const TrailStep &step: steps) {
            if (step.trace != TrailTrace::Earth || step.rest || step.level < ROCK_LEVEL || (step.level == ROCK_LEVEL && step.seed % 2 == 0)) {
                continue;
            }
            const auto roll = [&](const int number) { return hash01(step.seed, number, 1373); };
            const float out = render::Ramp(step.age, 0.0f, 0.14f) + 0.18f * render::Wave(step.age, 0.05f, 0.14f, 0.16f, 0.30f)
                              - render::Ramp(step.age, TrailStep::DURATION - 1.8f + 0.7f * roll(0), TrailStep::DURATION - 0.9f + 0.7f * roll(0));
            if (out <= 0.02f) {
                continue;
            }
            const assets::LoadedModel &rock = view.terrain.scenery().rock(step.seed);
            const float tall = step.size * step.grow(0.05f, 0.27f) * (0.45f + 0.75f * roll(1) * roll(1));
            const float scale = tall / (rock.bounds.max.y - rock.bounds.min.y);
            const Vector3 ahead = Vector3Normalize(Vector3Subtract(step.place, step.last));
            const float side = (step.seed / 2 % 2 == 0 ? 1.0f : -1.0f) * step.size * step.grow(0.15f, 0.40f) * (0.85f + 0.3f * roll(2));
            const Vector2 foot{step.place.x - ahead.z * side, step.place.z + ahead.x * side};
            const float height = view.terrain.heightAt(foot.x, foot.y) - tall * (1.15f - out);

            Matrix place = MatrixTranslate(0.0f, -rock.bounds.min.y, 0.0f);
            place = MatrixMultiply(place, MatrixScale(scale * 0.8f, scale * 1.1f, scale * 0.8f));
            place = MatrixMultiply(place, MatrixRotateY(roll(3) * 2.0f * PI));
            place = MatrixMultiply(place, MatrixRotate({ahead.x, 0.0f, ahead.z}, (side > 0.0f ? 1.0f : -1.0f) * (0.2f + 0.4f * roll(4))));
            place = MatrixMultiply(place, MatrixTranslate(foot.x, height, foot.y));
            if (view.lighting.sees({foot.x, height, foot.y}, 0.5f)) {
                view.lighting.drawModel(rock.at(Vector3Distance(view.camera.position, step.place)), place);
            }
        }
    }

    void drawTrailEffects(const std::span<const TrailStep> steps, const render::FrameView &view, const float night) {
        if (steps.empty()) {
            return;
        }
        drawDust(steps, view, night);
        drawFire(steps, view, night);

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        drawStorm(steps, view, false);
        EndBlendMode();

        const render::AdditiveScope additive;
        drawStorm(steps, view, true);
        drawSparks(steps, view);
    }
}
