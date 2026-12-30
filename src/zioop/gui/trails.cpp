#include "zioop/gui/trails.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lightning.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"

import std;

namespace gui {
    namespace {
        constexpr float STEP_LENGTH = 0.13f;
        constexpr float STEP_DURATION = 4.0f; // The same for all the monsters. Then the grass is back.
        constexpr float HEAL_START = 1.6f;    // The grass begins to grow.
        constexpr float REST_DELAY = 0.35f;   // A monster stands still after this time.
        constexpr float REST_AGE = 1.5f;      // The ground under it does not get older: the grass waits.
        constexpr float MARGIN = 1.0f;        // Of the map around the board, in cells.
        constexpr int ROCK_LEVEL = 3;         // First level of the golem that lifts rocks.
        constexpr int ARCH_LEVEL = 4;         // First level of the storm beast with lightning in the air.
        constexpr int BLAZE_LEVEL = 4;        // First level of the dragon with tall flames.
        constexpr int WAVE_LEVEL = 3;         // First level of the living light with waves.

        constexpr Color EMBER{255, 165, 60, 255};
        constexpr Color MAGIC_BLUE{40, 215, 255, 255};
        constexpr Color MAGIC_VIOLET{175, 85, 255, 255};

        // "shape" gives the paint from 0 to 1, for a place from -1 to 1 along the way and across it.
        Texture2D makeBrush(const std::function<float(float, float)> &shape) {
            constexpr int size = 64;
            Image image = GenImageColor(size, size, BLANK);
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    const float paint = shape((static_cast<float>(x) + 0.5f) / 32.0f - 1.0f, (static_cast<float>(y) + 0.5f) / 32.0f - 1.0f);
                    const auto level = static_cast<unsigned char>(255.0f * std::clamp(paint, 0.0f, 1.0f));
                    ImageDrawPixel(&image, x, y, {level, level, level, level});
                }
            }
            const Texture2D brush = LoadTextureFromImage(image);
            UnloadImage(image);
            SetTextureFilter(brush, TEXTURE_FILTER_BILINEAR);
            return brush;
        }

        unsigned char channel(const float value) {
            return static_cast<unsigned char>(255.0f * std::clamp(value, 0.0f, 1.0f));
        }

        Color shade(const Color color, const float tone) {
            return {channel(color.r / 255.0f * tone), channel(color.g / 255.0f * tone), channel(color.b / 255.0f * tone), 255};
        }

        // The 12 corners and the 20 faces of a small ball.
        constexpr float LONG = 0.851f;
        constexpr float SHORT = 0.526f;
        constexpr std::array<Vector3, 12> CORNERS{{
            {-SHORT, LONG, 0}, {SHORT, LONG, 0}, {-SHORT, -LONG, 0}, {SHORT, -LONG, 0}, {0, -SHORT, LONG}, {0, SHORT, LONG},
            {0, -SHORT, -LONG}, {0, SHORT, -LONG}, {LONG, 0, -SHORT}, {LONG, 0, SHORT}, {-LONG, 0, -SHORT}, {-LONG, 0, SHORT}
        }};
        constexpr std::array<std::array<std::size_t, 3>, 20> FACES{{
            {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
            {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}
        }};

        // A lump of earth: a ball with dents. Its light comes from the shader.
        void drawClod(const Vector3 middle, const float size, const float spin, const int seed, const Color color) {
            const Matrix turn = MatrixRotateXYZ({spin, spin * 0.7f + static_cast<float>(seed), spin * 1.3f});
            std::array<Vector3, CORNERS.size()> normals, corners;
            std::array<Color, CORNERS.size()> colors;
            for (std::size_t i = 0; i < CORNERS.size(); ++i) {
                const float dent = hash01(seed, static_cast<int>(i), 1301);
                normals[i] = Vector3Transform(CORNERS[i], turn);
                corners[i] = Vector3Add(middle, Vector3Scale(normals[i], size * (0.6f + 0.6f * dent)));
                colors[i] = shade(color, 0.55f + 0.9f * dent); // The bottom of the dents is dark.
            }
            for (const auto &face: FACES) {
                for (const std::size_t corner: face) {
                    rlColor4ub(colors[corner].r, colors[corner].g, colors[corner].b, 255);
                    rlNormal3f(normals[corner].x, normals[corner].y, normals[corner].z);
                    rlVertex3f(corners[corner].x, corners[corner].y, corners[corner].z);
                }
            }
        }
    }

    void Trails::load() {
        m_foot = makeBrush([](const float x, const float y) { return 1.0f - render::Ramp(std::hypot(x, y), 0.25f, 1.0f); });
        // Two feet dig, and push the earth between them and on both sides.
        m_furrow = makeBrush([](const float x, const float y) {
            const float ridges = 0.72f + 0.28f * std::cos(y * 2.0f * PI / 0.68f);
            return ridges * (1.0f - render::Ramp(std::abs(y), 0.72f, 1.0f)) * (1.0f - render::Ramp(std::abs(x), 0.55f, 1.0f));
        });
        m_ring = makeBrush([](const float x, const float y) {
            const float away = (std::hypot(x, y) - 0.85f) / 0.08f;
            return std::exp(-away * away);
        });
    }

    void Trails::unload() {
        for (Texture2D *brush: {&m_foot, &m_furrow, &m_ring}) {
            UnloadTexture(*brush);
            *brush = {};
        }
        UnloadRenderTexture(m_map);
        m_map = {};
    }

    void Trails::settle(const std::size_t width, const std::size_t height) {
        m_steps.clear();
        m_clods.clear();
        m_walkers.clear();
        UnloadRenderTexture(m_map);
        m_corner = {-0.5f - MARGIN, -0.5f - MARGIN};
        m_size = {static_cast<float>(width) + 2.0f * MARGIN, static_cast<float>(height) + 2.0f * MARGIN};
        const float detail = std::min(96.0f, 4096.0f / std::max(m_size.x, m_size.y)); // Points of the map in one cell.
        m_map = LoadRenderTexture(static_cast<int>(m_size.x * detail), static_cast<int>(m_size.y * detail));
        SetTextureFilter(m_map.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(m_map.texture, TEXTURE_WRAP_CLAMP);
    }

    Trails::Trace Trails::traceOf(const scene::AgentMotion &motion) {
        return render::FireLevel(motion) > 0 ? Trace::Fire
               : render::ForgeLevel(motion) > 0 ? Trace::Earth
               : render::StormLevel(motion) > 0 ? Trace::Storm
               : Trace::Light;
    }

    int Trails::levelOf(const scene::AgentMotion &motion) {
        // The new level only shows once the new body is there.
        return std::clamp(static_cast<int>(motion.level) - (motion.evolution ? 1 : 0), 1, MAX_LEVEL);
    }

    void Trails::update(const float deltaTime, const FrameView &view) {
        for (Step &step: m_steps) {
            step.age += deltaTime;
        }
        std::erase_if(m_steps, [](const Step &step) { return step.age > STEP_DURATION; });
        for (Clod &clod: m_clods) {
            clod.age += deltaTime;
        }
        std::erase_if(m_clods, [](const Clod &clod) { return clod.age > clod.life; });

        std::erase_if(m_walkers, [&](const auto &walker) { return !view.snapshot.agents.contains(walker.first); });
        for (const auto &[id, agent]: view.snapshot.agents) {
            const Vector3 feet = view.agentFeet(id, agent);
            Walker &walker = m_walkers.try_emplace(id, feet).first->second;
            const auto motion = view.scene.motions().find(id);
            if (motion == view.scene.motions().end() || motion->second.body == nullptr) {
                continue;
            }
            const Vector2 way{feet.x - walker.last.x, feet.z - walker.last.z};
            const float distance = Vector2Length(way);
            if (distance > 1.5f) {
                walker.last = feet; // It did not walk there.
                continue;
            }
            // Several steps in a slow picture: no hole in the trace.
            const Vector3 start = walker.last;
            const auto count = static_cast<int>(distance / STEP_LENGTH);
            const Trace trace = traceOf(motion->second);
            const float size = std::clamp(motion->second.body->height * motion->second.growth / 0.62f, 0.5f, 1.2f);
            const int level = levelOf(motion->second);
            for (int i = 1; i <= count; ++i) {
                const Vector3 place = Vector3Lerp(start, feet, static_cast<float>(i) * STEP_LENGTH / distance);
                Step step{.trace = trace, .place = place, .last = walker.last, .size = size, .level = level, .seed = m_nextSeed++, .owner = id};
                if (trace == Trace::Fire) {
                    const float side = size * step.grow(0.08f, 0.15f) * (walker.left ? -1.0f : 1.0f) / distance;
                    step.place = {place.x - way.y * side, place.y, place.z + way.x * side};
                }
                m_steps.push_back(step);
                if (trace == Trace::Earth) {
                    throwEarth(step, view.terrain);
                }
                walker = {place, !walker.left};
            }
            walker.still += deltaTime;
            holdGround({.trace = trace, .place = feet, .last = walker.last, .size = size, .level = level, .seed = m_nextSeed, .owner = id, .rest = true},
                       walker.still > REST_DELAY);
        }
    }

    void Trails::holdGround(const Step &here, const bool still) {
        const auto ground = std::ranges::find_if(m_steps, [&](const Step &step) {
            return step.rest && step.owner == here.owner && Vector3Distance(step.place, here.place) < 0.5f;
        });
        if (ground != m_steps.end()) {
            ground->age = std::min(ground->age, REST_AGE);
            ground->size = here.size; // It can grow there.
            ground->level = here.level;
        } else if (still) {
            m_steps.push_back(here);
            ++m_nextSeed;
        }
    }

    void Trails::collectLights(std::vector<PointLight> &lights, const float night) const {
        for (const Step &step: m_steps) {
            if ((step.seed % 4 != 0 && !step.rest) || step.trace == Trace::Earth) {
                continue;
            }
            const float flicker = 0.75f + 0.25f * std::sin(step.age * 21.0f + static_cast<float>(step.seed));
            const auto [color, strength] = step.trace == Trace::Fire
                                               ? std::pair{Vector3{1.0f, 0.36f, 0.07f}, 1.3f * flicker * (1.0f - render::Ramp(step.age, 0.5f, 2.4f))}
                                               : step.trace == Trace::Storm
                                               ? std::pair{Vector3{0.10f, 0.75f, 1.0f}, 1.2f * flicker * (1.0f - render::Ramp(step.age, 0.2f, 2.0f))}
                                               : std::pair{Vector3{0.05f, 0.70f, 1.0f}, 0.6f * (1.0f - render::Ramp(step.age, 0.5f, 3.2f))};
            if (strength > 0.02f) {
                lights.push_back({
                    .position = {step.place.x, step.place.y + 0.12f, step.place.z},
                    .color = Vector3Scale(color, strength * step.grow(0.5f, 1.6f) * (0.25f + 0.75f * night)),
                    .radius = step.grow(0.6f, 1.4f)
                });
            }
        }
    }

    void Trails::paint(Lighting &lighting, const float time) const {
        if (m_map.id == 0) {
            return;
        }
        const float detail = static_cast<float>(m_map.texture.width) / m_size.x;
        BeginTextureMode(m_map);
        ClearBackground(BLANK);
        // Where two steps meet, the strongest one stays: the trace is even.
        rlSetBlendFactorsSeparate(RL_ONE, RL_ONE, RL_ONE, RL_ONE, RL_MAX, RL_MAX);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
        const auto stamp = [&](const Texture2D &brush, const Step &step, const Vector2 size, const Color paint) {
            const Rectangle place{(step.place.x - m_corner.x) * detail, (step.place.z - m_corner.y) * detail, size.x * detail, size.y * detail};
            const float angle = std::atan2(step.place.z - step.last.z, step.place.x - step.last.x) * RAD2DEG;
            DrawTexturePro(brush, {0.0f, 0.0f, 64.0f, 64.0f}, place, {place.width * 0.5f, place.height * 0.5f}, angle, paint);
        };
        // Red: burnt. Green: ploughed. Blue: lightning. Alpha: embers in the burnt ground, living light elsewhere.
        for (const Step &step: m_steps) {
            const float age = step.age;
            const float healed = std::clamp((age - HEAL_START) / (STEP_DURATION - HEAL_START), 0.0f, 1.0f);
            const float start = std::min(age * (step.rest ? 1.5f : 8.0f), 1.0f);
            const float spread = step.rest ? step.grow(3.6f, 1.6f) : 1.0f; // Wider under a monster that stands still.
            switch (step.trace) {
                case Trace::Fire: {
                    const float wide = step.size * spread * step.grow(0.36f, 0.80f) * (step.rest ? 1.2f : 0.75f + 0.5f * hash01(step.seed, 0, 1303));
                    stamp(m_foot, step, {wide, wide}, {
                              channel(start * (1.0f - healed)), 0, 0, channel(start * step.grow(0.55f, 1.0f) * std::exp(-age * step.grow(1.1f, 0.6f)))
                          });
                    break;
                }
                case Trace::Earth:
                    stamp(m_furrow, step, {(step.rest ? step.grow(1.1f, 1.2f) : 0.36f) * step.size, spread * step.grow(0.34f, 0.84f) * step.size}, {0, channel(start * step.grow(0.7f, 1.0f) * (1.0f - healed)), 0, 0});
                    break;
                case Trace::Storm: {
                    const float wide = step.size * spread * step.grow(0.42f, 1.10f);
                    stamp(m_foot, step, {wide, wide}, {0, 0, channel(start * step.grow(0.6f, 1.0f) * (1.0f - age / STEP_DURATION)), 0});
                    break;
                }
                case Trace::Light: {
                    // The ground lights up around the foot, and a thin wave runs away from it.
                    const float wide = step.size * spread * step.grow(0.6f, 1.5f) * (0.35f + 0.45f * (1.0f - std::exp(-age * 5.0f)));
                    const float wave = 0.3f + step.grow(0.8f, 2.2f) * age;
                    stamp(m_foot, step, {wide, wide}, {0, 0, 0, channel(step.grow(0.5f, 1.0f) * std::exp(-age * 0.4f) * (1.0f - render::Ramp(age, 2.4f, STEP_DURATION)))});
                    if (step.level >= WAVE_LEVEL && step.seed % 2 == 0 && !step.rest) {
                        stamp(m_ring, step, {wave, wave}, {0, 0, 0, channel(0.6f * std::exp(-age * 2.2f))});
                    }
                    break;
                }
            }
        }
        EndBlendMode();
        EndTextureMode();
        lighting.setTrails(m_map.texture, {m_corner.x, m_corner.y, m_size.x, m_size.y}, std::fmod(time, 1000.0f));
    }

    // The feet throw it on both sides. It falls, then stays there until the grass comes back.
    void Trails::throwEarth(const Step &step, const Terrain &terrain) {
        const Vector3 ahead = Vector3Normalize(Vector3Subtract(step.place, step.last));
        for (int k = 0; k < 1 + 2 * step.level; ++k) {
            const int seed = step.seed * 8 + k;
            const auto roll = [&](const int number) { return hash01(seed, number, 1307); };
            const float side = (k % 2 == 0 ? 1.0f : -1.0f) * step.size * step.grow(0.7f, 1.7f) * (0.10f + 0.24f * roll(1));
            const float along = step.size * 0.16f * (roll(2) - 0.6f);
            const float size = step.size * step.grow(0.8f, 1.35f) * (0.007f + 0.022f * roll(3) * roll(3) * roll(3));
            Vector3 rest{step.place.x + ahead.x * along - ahead.z * side, 0.0f, step.place.z + ahead.z * along + ahead.x * side};
            rest.y = terrain.heightAt(rest.x, rest.z) + size * 0.45f;
            m_clods.push_back({
                .start = {step.place.x, rest.y, step.place.z},
                .rest = rest,
                .size = size,
                .air = 0.16f + 0.22f * roll(0),
                .life = STEP_DURATION - 1.2f * roll(4),
                .seed = seed,
                .color = shade({74, 53, 38, 255}, 0.7f + 0.6f * roll(5))
            });
        }
    }

    void Trails::drawEarth(const FrameView &view) const {
        view.lighting.beginShapes();
        rlBegin(RL_TRIANGLES);
        for (const Clod &clod: m_clods) {
            // Too small on the screen, or behind the camera: nobody sees it.
            if (clod.size < 0.0011f * Vector3Distance(view.camera.position, clod.rest) || !view.lighting.sees(clod.rest, 0.5f)) {
                continue;
            }
            const float time = std::min(clod.age, clod.air);
            Vector3 place = Vector3Lerp(clod.start, clod.rest, time / clod.air);
            place.y += 4.9f * time * (clod.air - time);
            const float left = 1.0f - render::Ramp(clod.age, clod.life - 0.9f, clod.life);
            drawClod(place, clod.size * left, 9.0f * time + static_cast<float>(clod.seed % 7), clod.seed, clod.color);
        }
        rlEnd();
        view.lighting.endShapes();
    }

    void Trails::drawRocks(const FrameView &view) const {
        for (const Step &step: m_steps) {
            // One step in two for the first level that lifts them, then all the steps.
            if (step.trace != Trace::Earth || step.rest || step.level < ROCK_LEVEL || (step.level == ROCK_LEVEL && step.seed % 2 == 0)) {
                continue;
            }
            const auto roll = [&](const int number) { return hash01(step.seed, number, 1373); };
            // It springs out of the ground, a bit too high, then the ground swallows it.
            const float out = render::Ramp(step.age, 0.0f, 0.14f) + 0.18f * render::Wave(step.age, 0.05f, 0.14f, 0.16f, 0.30f)
                              - render::Ramp(step.age, STEP_DURATION - 1.8f + 0.7f * roll(0), STEP_DURATION - 0.9f + 0.7f * roll(0));
            if (out <= 0.02f) {
                continue;
            }
            const LoadedModel &rock = view.terrain.rock(step.seed);
            const float tall = step.size * step.grow(0.05f, 0.27f) * (0.45f + 0.75f * roll(1) * roll(1));
            const float scale = tall / (rock.bounds.max.y - rock.bounds.min.y);
            const Vector3 ahead = Vector3Normalize(Vector3Subtract(step.place, step.last));
            const float side = (step.seed / 2 % 2 == 0 ? 1.0f : -1.0f) * step.size * step.grow(0.15f, 0.40f) * (0.85f + 0.3f * roll(2));
            const Vector2 foot{step.place.x - ahead.z * side, step.place.z + ahead.x * side};
            const float height = view.terrain.heightAt(foot.x, foot.y) - tall * (1.15f - out);

            // Narrow and tall, it leans away from the golem.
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

    void Trails::drawFire(const FrameView &view, const float night) const {
        view.terrain.beginFlames(view.elapsed);
        for (const Step &step: m_steps) {
            if (step.trace != Trace::Fire || step.rest || step.age > 2.6f || (step.level == 1 && step.seed % 2 == 0)) {
                continue;
            }
            for (int k = 0; k < (step.level + 1) / 2 + 1; ++k) {
                const int seed = step.seed * 4 + k;
                const auto roll = [&](const int number) { return hash01(seed, number, 1319); };
                // Each small flame grows, then dies at its own time.
                const float left = render::Wave(step.age, 0.05f * static_cast<float>(k), 0.25f, 0.4f + 0.8f * roll(0), 1.2f + 1.3f * roll(1));
                if (left <= 0.02f) {
                    continue;
                }
                const Vector3 offset = render::Around(roll(2) * 2.0f * PI, step.size * step.grow(0.10f, 0.30f) * roll(3), 0.0f);
                Vector3 foot = Vector3Add(step.place, offset);
                foot.y -= 0.015f;
                const bool blaze = step.level >= BLAZE_LEVEL && k == 0 && step.seed % (7 - step.level) == 0;
                const float tall = step.size * step.grow(0.7f, blaze ? 3.0f : 1.6f) * (0.12f + 0.16f * roll(4)) * (0.45f + 0.55f * left);
                render::DrawFlame(view, view.terrain.torchFire(), foot, {0.0f, tall, 0.0f}, tall * (blaze ? 0.6f : 0.85f), seed, left);
            }
        }
        view.terrain.endFlames();

        const render::AdditiveScope additive;
        for (const Step &step: m_steps) {
            for (int k = 0; step.trace == Trace::Fire && !step.rest && k < step.level + 1; ++k) {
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

    void Trails::drawDust(const FrameView &view, const float night) const {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        for (const Step &step: m_steps) {
            const bool fire = step.trace == Trace::Fire;
            if (step.rest || (!fire && step.trace != Trace::Earth)) {
                continue;
            }
            for (int k = 0; k < 2; ++k) {
                const auto roll = [&](const int number) { return hash01(step.seed * 2 + k, number, 1327); };
                // Brown dust under the golem, and a thin smoke when the flames of the dragon die.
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

    void Trails::drawStorm(const FrameView &view, const bool light) const {
        const render::Lightning lightning(view, light);
        const int beat = static_cast<int>(view.elapsed * 12.0f);
        const auto onGround = [&](Vector3 place, const float up) {
            place.y = view.terrain.heightAt(place.x, place.z) + up;
            return place;
        };
        for (const Step &step: m_steps) {
            if (step.trace != Trace::Storm) {
                continue;
            }
            const float left = 1.0f - render::Ramp(step.age, 0.3f, 2.8f);
            const auto roll = [&](const int number) { return hash01(step.seed + beat * 31, number, 1361); };
            const auto near = [&](const int number, const float reach, const float up) {
                const Vector3 offset = render::Around(roll(number) * 2.0f * PI, step.size * step.grow(0.7f, 1.9f) * reach * (0.4f + 0.6f * roll(number + 1)), 0.0f);
                return onGround(Vector3Add(step.place, offset), up);
            };
            const float width = step.size * step.grow(0.011f, 0.024f);
            // The current runs along the way, then dies piece by piece.
            if (roll(0) < 0.15f + 0.85f * left) {
                lightning.arc(onGround(step.last, 0.035f), onGround(step.place, 0.035f), width * (0.6f + 0.7f * left), 0.75f, step.seed, left);
            }
            // Small arcs jump out of the ground.
            if (roll(1) < step.grow(0.12f, 0.50f) * left) {
                lightning.arc(near(2, 0.10f, 0.02f), near(4, 0.30f, 0.03f + step.grow(0.08f, 0.30f) * roll(6)), width * 0.8f, step.grow(0.5f, 0.25f), step.seed + 17, 0.4f + 0.6f * left);
            }
            // Big ones cross the air above the trace.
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

    void Trails::drawSparks(const FrameView &view) const {
        for (const Step &step: m_steps) {
            for (int k = 0; step.trace == Trace::Light && !step.rest && k < 1 + step.level * 3 / 2; ++k) {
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

    void Trails::drawEffects(const FrameView &view, const float night) const {
        if (m_steps.empty()) {
            return;
        }
        drawDust(view, night);
        drawFire(view, night);

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        drawStorm(view, false);
        EndBlendMode();

        const render::AdditiveScope additive;
        drawStorm(view, true);
        drawSparks(view);
    }
}
