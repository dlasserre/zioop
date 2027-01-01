#include "zioop/gui/render/mystery_box_renderer.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"

import std;


namespace gui::render {
    using Box = scene::MysteryBox;
    using Clip = Box::Clip;

    static constexpr float FramesPerSecond = 1000.0f / 17.0f; // raylib reads the clips every 17 ms.
    static constexpr float BlendDuration = 0.25f;

    // Moments of the clips when the light bursts.
    static constexpr float BuiltAt = 1.85f;
    static constexpr float OpenedAt = 0.78f;
    static constexpr float ClosedAt = 1.10f;
    static constexpr float CaughtAt = 1.10f;

    struct Style {
        Color color;
        Color pale;
        int rays;
        int sparks;
        float force;
    };

    static constexpr std::array<Style, 3> Styles{{
        {{70, 190, 255, 255}, {200, 238, 255, 255}, 7, 14, 0.75f},
        {{175, 95, 255, 255}, {232, 210, 255, 255}, 10, 22, 0.95f},
        {{255, 170, 50, 255}, {255, 236, 190, 255}, 14, 34, 1.2f}
    }};

    // The light of a gift says what it is: apple, cake, meat, magic water.
    static constexpr std::array<Color, 4> GiftColors{{
        {255, 92, 70, 255}, {255, 150, 200, 255}, {255, 140, 60, 255}, {80, 175, 255, 255}
    }};

    static Color GiftColor(const int type) {
        return GiftColors[static_cast<std::size_t>(std::clamp(type, 0, 3))];
    }

    static const ModelAnimation &AnimationOf(const FrameView &view, const Box &box, const Clip clip) {
        const auto &mystery = view.assets.mysteryBox(box.rarity);
        return mystery.body.get().animations[mystery.clips[static_cast<std::size_t>(clip)]];
    }

    static int FrameOf(const FrameView &view, const Box &box, const Clip clip, const float age) {
        const int count = AnimationOf(view, box, clip).frameCount;
        const int frame = static_cast<int>(std::max(age, 0.0f) * FramesPerSecond);
        const bool loops = clip == Clip::Idle || clip == Clip::OpenIdle;
        return loops ? frame % std::max(count - 1, 1) : std::min(frame, count - 1);
    }

    static Matrix Place(const FrameView &view, const Box &box) {
        // The runes lie flat: they rest on the highest bump of the cell.
        float ground = view.terrain.heightAt(box.cell.x, box.cell.y);
        for (int i = 0; i < 12; ++i) {
            const Vector3 around = Around(static_cast<float>(i) * PI / 6.0f, 0.38f, 0.0f);
            ground = std::max(ground, view.terrain.heightAt(box.cell.x + around.x, box.cell.y + around.z));
        }
        return PlacementTransform({box.cell.x, ground, box.cell.y}, box.facing, 1.0f);
    }

    static Vector3 GroundOf(const Matrix &world) {
        return {world.m12, world.m13, world.m14};
    }

    static void SetPose(const FrameView &view, const Box &box) {
        const auto &mystery = view.assets.mysteryBox(box.rarity);
        Pose pose{
            .animation = mystery.clips[static_cast<std::size_t>(box.clip)],
            .frame = FrameOf(view, box, box.clip, box.age)
        };
        if (box.age < BlendDuration && box.clip != Clip::Spawn) {
            pose.previousAnimation = mystery.clips[static_cast<std::size_t>(box.previous)];
            pose.previousFrame = FrameOf(view, box, box.previous, box.previousAge);
            pose.previousShare = 1.0f - Ramp(box.age, 0.0f, BlendDuration);
        }
        view.creatures.setPose(mystery.body.get(), pose);
    }

    // Needs the pose of this box.
    static Vector3 CoreOf(const FrameView &view, const Box &box, const Matrix &world) {
        const auto &mystery = view.assets.mysteryBox(box.rarity);
        const Model &model = mystery.body.get().model;
        const Vector3 rest = model.bindPose[mystery.core].translation;
        return Vector3Transform(Vector3Transform(rest, model.meshes[0].boneMatrices[mystery.core]), world);
    }

    // From 0, hidden in the ground, to 1.
    static float Awake(const Box &box) {
        return box.clip == Clip::Spawn ? Ramp(box.age, 0.3f, 1.8f) : box.clip == Clip::Despawn ? 1.0f - Ramp(box.age, 0.2f, 1.2f) : 1.0f;
    }

    static float Opened(const Box &box) {
        switch (box.clip) {
            case Clip::Open: return Ramp(box.age, 0.70f, 1.0f);
            case Clip::OpenIdle:
            case Clip::Give: return 1.0f;
            case Clip::Despawn: return box.previous == Clip::Idle ? 0.0f : 1.0f - Ramp(box.age, 0.0f, 0.35f);
            default: return 0.0f;
        }
    }

    // Seconds since the burst of light of this clip, negative before.
    static float SinceBurst(const Box &box) {
        switch (box.clip) {
            case Clip::Spawn: return box.age - BuiltAt;
            case Clip::Idle: return box.previous == Clip::Spawn ? box.previousAge + box.age - BuiltAt : -1.0f;
            case Clip::Open: return box.age - OpenedAt;
            case Clip::Despawn: return box.age - ClosedAt;
            default: return -1.0f;
        }
    }

    // Full at once, then it dies quickly.
    static float Flash(const float since, const float speed = 5.0f) {
        return since < 0.0f ? 0.0f : std::exp(-since * speed);
    }

    static float GiftSize(const float age) {
        return Wave(age, 0.12f, 0.40f, 1.05f, 1.20f);
    }

    // The clip carries the first gift out of the box. Its last part leads to the monster, wherever it stands now.
    static Vector3 GiftPlace(const FrameView &view, const Box &box, const Matrix &world, const std::size_t gift, const float age) {
        const auto &animation = AnimationOf(view, box, Clip::Give);
        const int bone = view.assets.mysteryBox(box.rarity).gift;
        const auto at = [&](const float time) {
            // Between two pictures of the clip, for a smooth trail.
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
            place = Vector3Add(place, Vector3Scale(Vector3Subtract(hands, at(CaughtAt)), Ramp(age, 0.45f, CaughtAt)));
        }
        if (box.gifts.size() > 1) {
            // They fan out in the air instead of following each other on one line.
            const float side = std::sin(static_cast<float>(gift) * 2.4f + 0.6f) * 0.15f * Wave(age, 0.42f, 0.7f, 0.7f, CaughtAt);
            const float angle = box.facing * DEG2RAD;
            place = Vector3Add(place, {std::cos(angle) * side, 0.0f, -std::sin(angle) * side});
        }
        return place;
    }

    void DrawMysteryBoxes(const FrameView &view) {
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
            const Matrix world = Place(view, box);
            SetPose(view, box);
            const float flash = Flash(SinceBurst(box), 4.0f);
            const float shake = box.clip == Clip::Open ? Wave(box.age, 0.1f, 0.7f, 0.8f, 1.0f) : 0.0f;
            const float ember = 0.55f + 0.15f * std::sin(view.elapsed * 2.4f + box.cell.x) + 0.8f * Opened(box) + 1.2f * flash + 0.9f * shake;
            view.creatures.draw(view.lighting, view.assets.mysteryBox(box.rarity).body.get(), world,
                                ColorVector(color, (0.9f * flash + 0.35f * shake) * force), ember);

            for (std::size_t i = 0; i < box.gifts.size(); ++i) {
                const float age = box.giftAge(i);
                const float size = GiftSize(age);
                const auto *item = view.assets.resource(box.gifts[i]);
                if (size <= 0.0f || !item) {
                    continue;
                }
                const float scale = 0.16f / std::max(item->height, 0.01f) * size;
                const Matrix centered = MatrixTranslate(0.0f, -item->minY - item->height * 0.5f, 0.0f);
                view.lighting.drawModel(item->resource.get().model,
                                        MatrixMultiply(centered, PlacementTransform(GiftPlace(view, box, world, i, age),
                                                                                    age * 260.0f, scale)), WHITE);
            }
        }
    }

    // A straight beam that faces the eye and fades from one end to the other.
    static void DrawBeam(const FrameView &view, const Vector3 from, const Vector3 to, const float widthFrom, const float widthTo,
                         const Color color, const float strengthFrom, const float strengthTo) {
        const Vector3 along = Vector3Subtract(to, from);
        const Vector3 side = Vector3Normalize(Vector3CrossProduct(along, Vector3Subtract(view.camera.position, from)));
        const auto corner = [&](const Vector3 point, const float offset, const float v, const float strength) {
            const Color shade = Fade(color, std::clamp(strength, 0.0f, 1.0f));
            rlColor4ub(shade.r, shade.g, shade.b, shade.a);
            rlTexCoord2f(0.5f, v);
            rlVertex3f(point.x + side.x * offset, point.y + side.y * offset, point.z + side.z * offset);
        };
        rlSetTexture(view.assets.glow().id);
        rlBegin(RL_QUADS);
        corner(from, -widthFrom * 0.5f, 0.0f, strengthFrom);
        corner(from, widthFrom * 0.5f, 1.0f, strengthFrom);
        corner(to, widthTo * 0.5f, 1.0f, strengthTo);
        corner(to, -widthTo * 0.5f, 0.0f, strengthTo);
        rlEnd();
        rlSetTexture(0);
    }

    // A column of light. It fades upwards and on its sides, so that it never looks like a tube.
    static void DrawColumn(const FrameView &view, const Vector3 base, const float radiusLow, const float radiusHigh, const float height,
                           const Color color, const float strengthLow, const float strengthHigh) {
        constexpr int steps = 28;
        const float eye = std::atan2(view.camera.position.z - base.z, view.camera.position.x - base.x);
        const auto corner = [&](const int step, const bool high) {
            const float angle = static_cast<float>(step) * 2.0f * PI / steps;
            const float facing = std::abs(std::cos(angle - eye));
            const Color shade = Fade(color, std::clamp((high ? strengthHigh : strengthLow) * facing * facing, 0.0f, 1.0f));
            const Vector3 point = Vector3Add(base, Around(angle, high ? radiusHigh : radiusLow, high ? height : 0.0f));
            rlColor4ub(shade.r, shade.g, shade.b, shade.a);
            rlVertex3f(point.x, point.y, point.z);
        };
        rlSetTexture(rlGetTextureIdDefault()); // 0 would keep the texture of the last beam.
        rlBegin(RL_QUADS);
        for (int step = 0; step < steps; ++step) {
            corner(step, false);
            corner(step, true);
            corner(step + 1, true);
            corner(step + 1, false);
        }
        rlEnd();
    }

    // Sparks thrown from one point, that fall again.
    static void DrawBurst(const FrameView &view, const Vector3 middle, const int count, const float reach, const float rise,
                          const float since, const float duration, const unsigned seed, const Color color, const Color pale) {
        if (since < 0.0f || since >= duration) {
            return;
        }
        for (int k = 0; k < count; ++k) {
            const float speed = 0.45f + 0.55f * hash01(k, 1, seed);
            const float life = since / (duration * (0.6f + 0.4f * hash01(k, 2, seed)));
            if (life >= 1.0f) {
                continue;
            }
            const float slow = 1.0f - (1.0f - life) * (1.0f - life);
            const Vector3 way = Around(static_cast<float>(k) * 2.39996f, reach * speed * slow,
                                       rise * (0.3f + 0.7f * hash01(k, 3, seed)) * slow - 0.9f * since * since);
            DrawGlow(view, Vector3Add(middle, way), 0.075f * (1.0f - 0.6f * life), k % 3 == 0 ? pale : color, 1.3f * (1.0f - life));
        }
    }

    static void DrawShock(const FrameView &view, const Vector3 ground, const float reach, const float since, const float duration, const Color color,
                          const float strength) {
        if (since < 0.0f || since >= duration) {
            return;
        }
        const float life = since / duration;
        const float slow = 1.0f - (1.0f - life) * (1.0f - life);
        DrawGroundRing(view, ground, 0.15f + reach * slow, 0.05f + 0.16f * slow, Fade(color, std::clamp(strength * (1.0f - life) * (1.0f - life), 0.0f, 1.0f)));
    }

    // Dust of light that climbs around the box, or falls back into it.
    static void DrawDust(const FrameView &view, const Vector3 base, const int count, const float speed, const float low, const float high,
                         const float radiusLow, const float radiusHigh, const unsigned seed, const Color color, const Color pale, const float strength) {
        if (strength <= 0.01f) {
            return;
        }
        for (int k = 0; k < count; ++k) {
            const float turn = view.elapsed * speed * (0.7f + 0.6f * hash01(k, 1, seed)) + hash01(k, 2, seed);
            const float life = turn - std::floor(turn);
            const float angle = static_cast<float>(k) * 2.39996f + life * 3.5f;
            const float radius = Lerp(radiusLow, radiusHigh, life) * (0.7f + 0.3f * hash01(k, 3, seed));
            DrawGlow(view, Vector3Add(base, Around(angle, radius, Lerp(low, high, life))), 0.055f, k % 3 == 0 ? pale : color,
                     strength * 4.0f * life * (1.0f - life));
        }
    }

    static void DrawSpawnLight(const FrameView &view, const Box &box, const Vector3 ground, const Vector3 core) {
        const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
        const float drawn = Ramp(box.age, 0.0f, 0.6f);
        DrawGroundRing(view, ground, 0.10f + 0.34f * drawn, 0.12f, Fade(color, std::min(0.9f * force * Wave(box.age, 0.0f, 0.3f, 1.7f, 2.4f), 1.0f)));
        const float column = Wave(box.age, 0.15f, 0.7f, 1.6f, 2.2f) * force;
        const float height = (1.4f + 0.6f * force) * Ramp(box.age, 0.15f, 1.0f);
        DrawColumn(view, ground, 0.36f, 0.30f, height, color, 0.42f * column, 0.0f);
        DrawColumn(view, ground, 0.17f, 0.10f, height * 1.15f, pale, 0.30f * column, 0.0f);
        DrawDust(view, ground, sparks, 0.8f, 0.03f, 1.15f, 0.44f, 0.12f, 61, color, pale, Wave(box.age, 0.15f, 0.5f, 1.6f, 1.95f));
        DrawGlow(view, core, 0.5f, color, 0.35f * column);
    }

    static void DrawIdleLight(const FrameView &view, const Box &box, const Vector3 ground, const Vector3 core, const float strength) {
        const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
        const float breath = 0.8f + 0.2f * std::sin(view.elapsed * 2.4f + box.cell.x);
        // What holds the box in the air: a cone of light between the crystal and the runes.
        DrawColumn(view, ground, 0.37f, 0.14f, core.y - ground.y, color, 0.26f * strength * breath * force, 0.05f * strength);
        const float beat = view.elapsed * 0.45f + box.cell.x * 0.37f;
        const float wave = beat - std::floor(beat);
        DrawGroundRing(view, ground, 0.12f + 0.42f * wave, 0.10f, Fade(color, std::min(0.75f * strength * force * 4.0f * wave * (1.0f - wave) * (1.0f - wave), 1.0f)));
        DrawDust(view, ground, sparks / 2, 0.32f, 0.05f, 1.05f, 0.34f, 0.42f, 83, color, pale, 0.75f * strength);
        DrawGlow(view, core, 0.7f * breath + 0.2f, color, 0.24f * strength * force);
    }

    static void DrawOpenLight(const FrameView &view, const Box &box, const Vector3 core, const float strength) {
        const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
        for (int k = 0; k < rays; ++k) {
            const float seed = hash01(k, 7, 97);
            const float angle = static_cast<float>(k) * 2.0f * PI / static_cast<float>(rays) + view.elapsed * 0.35f;
            const float beat = 0.6f + 0.4f * std::sin(view.elapsed * (1.6f + seed) + seed * 9.0f);
            const float lean = 0.22f + 0.30f * seed;
            const Vector3 way = Vector3Normalize(Around(angle, lean, 1.0f));
            const float length = (0.75f + 0.45f * seed) * (0.7f + 0.4f * force) * strength;
            DrawBeam(view, Vector3Add(core, Vector3Scale(way, 0.05f)), Vector3Add(core, Vector3Scale(way, length)), 0.05f, 0.24f,
                     k % 3 == 0 ? pale : color, 0.55f * beat * strength * force, 0.0f);
        }
        DrawGlow(view, core, 0.9f, color, 0.42f * strength * force);
        DrawGlow(view, core, 0.36f, pale, 0.55f * strength);
        DrawDust(view, core, sparks / 2, 0.55f, 0.05f, 0.85f, 0.08f, 0.30f, 131, color, pale, strength);
    }

    static void DrawClosingLight(const FrameView &view, const Box &box, const Vector3 ground, const Vector3 core) {
        const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
        const float closing = Ramp(box.age, 0.2f, ClosedAt);
        const float column = Wave(box.age, 0.05f, 0.4f, 0.95f, 1.35f) * force;
        const float radius = Lerp(0.38f, 0.04f, closing);
        DrawColumn(view, ground, radius, radius * 0.8f, 1.8f, color, 0.55f * column, 0.0f);
        for (int k = 0; k < sparks; ++k) {
            const float late = 0.35f * hash01(k, 5, 151);
            const float way = Ramp(box.age, 0.05f + late, 0.70f + late);
            const Vector3 from = Vector3Add(core, Around(static_cast<float>(k) * 2.39996f + way * 2.5f, 0.62f * (1.0f - way), (hash01(k, 6, 151) - 0.4f) * 0.8f * (1.0f - way)));
            DrawGlow(view, from, 0.07f, k % 3 == 0 ? pale : color, 3.6f * way * (1.0f - way));
        }
    }

    static void DrawGiftLight(const FrameView &view, const Box &box, const Matrix &world, const Vector3 ground) {
        for (std::size_t i = 0; i < box.gifts.size(); ++i) {
            const float age = box.giftAge(i);
            const Color color = GiftColor(box.gifts[i]);
            if (const float size = GiftSize(age); size > 0.0f) {
                std::array<Vector3, 12> trail{};
                std::array<float, 12> widths{};
                for (std::size_t k = 0; k < trail.size(); ++k) {
                    const float share = static_cast<float>(k) / static_cast<float>(trail.size() - 1);
                    trail[k] = GiftPlace(view, box, world, i, std::max(age - 0.26f * share, 0.0f));
                    widths[k] = 0.11f * size * (1.0f - share);
                }
                DrawBand(view, trail, widths, Fade(color, 0.7f));
                DrawGlow(view, trail[0], 0.34f, color, 0.6f * size);
            }
            // The monster catches it.
            const float since = age - CaughtAt;
            if (since >= 0.0f && since < 0.7f) {
                const Vector3 hands = GiftPlace(view, box, world, i, CaughtAt);
                DrawGlow(view, hands, 0.35f + 0.5f * since, color, 0.75f * Flash(since));
                DrawShock(view, {hands.x, ground.y, hands.z}, 0.30f, since, 0.5f, color, 0.8f);
                DrawBurst(view, hands, 9, 0.30f, 0.35f, since, 0.6f, 211u + static_cast<unsigned>(i), color, WHITE);
            }
        }
    }

    void DrawMysteryGlow(const FrameView &view, const float night) {
        if (view.scene.boxes().empty()) {
            return;
        }
        const AdditiveScope additive;
        rlDisableBackfaceCulling();
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
            const Matrix world = Place(view, box);
            const Vector3 ground = GroundOf(world);
            SetPose(view, box);
            const Vector3 core = CoreOf(view, box, world);
            const float eye = 0.72f + 0.28f * night; // A bright sky burns quickly.

            if (box.clip == Clip::Spawn) {
                DrawSpawnLight(view, box, ground, core);
            }
            const float calm = box.clip == Clip::Spawn ? Ramp(box.age, 1.8f, 2.5f) : box.clip == Clip::Despawn ? 1.0f - Ramp(box.age, 0.0f, 0.5f) : 1.0f;
            if (calm > 0.0f) {
                DrawIdleLight(view, box, ground, core, calm * eye);
            }
            if (box.clip == Clip::Open) {
                // The light leaks through the cracks while the lid holds.
                const float leak = Wave(box.age, 0.08f, 0.6f, OpenedAt, 0.95f);
                for (int k = 0; k < 9 && leak > 0.0f; ++k) {
                    const float flicker = hash01(k, static_cast<int>(view.elapsed * 14.0f), 173);
                    const Vector3 way = Vector3Normalize(Around(static_cast<float>(k) * 2.39996f, 1.0f, 0.55f * hash01(k, 4, 173)));
                    DrawBeam(view, Vector3Add(core, Vector3Scale(way, 0.16f)), Vector3Add(core, Vector3Scale(way, 0.45f + 0.30f * flicker)), 0.03f, 0.10f,
                             pale, 0.8f * leak * flicker * force, 0.0f);
                }
            }
            if (const float opened = Opened(box); opened > 0.0f) {
                DrawOpenLight(view, box, core, opened * eye);
            }
            if (box.clip == Clip::Despawn) {
                DrawClosingLight(view, box, ground, core);
            }
            DrawGiftLight(view, box, world, ground);

            const float since = SinceBurst(box);
            const float flash = Flash(since, 6.0f) * force * eye;
            if (flash > 0.01f) {
                DrawGlow(view, core, 1.5f + since, color, 0.75f * flash);
                DrawGlow(view, core, 0.7f, pale, 0.8f * flash);
            }
            DrawShock(view, ground, 0.55f + 0.45f * force, since, 0.8f, color, force);
            DrawBurst(view, core, sparks, 0.45f + 0.30f * force, 0.55f + 0.25f * force, since, 1.0f, 41, color, pale);
        }
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling();
    }

    void CollectMysteryLights(const FrameView &view, const float night, std::vector<PointLight> &lights) {
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = Styles[box.rarity];
            const Matrix world = Place(view, box);
            SetPose(view, box);
            const Vector3 core = CoreOf(view, box, world);
            const float day = 0.35f + 0.65f * night;
            const float flash = Flash(SinceBurst(box), 4.0f) * force;
            const float building = box.clip == Clip::Spawn ? Wave(box.age, 0.1f, 0.7f, 1.6f, 2.2f) : 0.0f;
            const float power = day * (Awake(box) * (0.8f + 0.7f * Opened(box)) + 0.6f * building) + 2.2f * flash;
            lights.push_back({
                .position = {core.x, std::max(core.y, GroundOf(world).y + 0.25f), core.z},
                .color = ColorVector(color, power),
                .radius = 2.0f + 0.5f * Opened(box) + 1.2f * std::min(flash, 1.0f),
                .priority = true
            });

            int flying = 0;
            for (std::size_t i = 0; i < box.gifts.size() && flying < 3; ++i) {
                const float age = box.giftAge(i);
                const float shine = std::max(0.8f * GiftSize(age), 1.6f * Flash(age - CaughtAt, 4.0f));
                if (age > 0.12f && shine > 0.03f) {
                    lights.push_back({
                        .position = GiftPlace(view, box, world, i, std::min(age, CaughtAt)),
                        .color = ColorVector(GiftColor(box.gifts[i]), day * shine),
                        .radius = 1.1f,
                        .priority = true
                    });
                    ++flying;
                }
            }
        }
    }
}
