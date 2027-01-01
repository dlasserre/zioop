#include "zioop/gui/world/trails/clods.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        unsigned char channel(const float value) {
            return static_cast<unsigned char>(255.0f * std::clamp(value, 0.0f, 1.0f));
        }

        Color shade(const Color color, const float tone) {
            return {channel(color.r / 255.0f * tone), channel(color.g / 255.0f * tone), channel(color.b / 255.0f * tone), 255};
        }

        constexpr float Long = 0.851f;
        constexpr float Short = 0.526f;
        constexpr std::array<Vector3, 12> Corners{{
            {-Short, Long, 0}, {Short, Long, 0}, {-Short, -Long, 0}, {Short, -Long, 0}, {0, -Short, Long}, {0, Short, Long},
            {0, -Short, -Long}, {0, Short, -Long}, {Long, 0, -Short}, {Long, 0, Short}, {-Long, 0, -Short}, {-Long, 0, Short}
        }};
        constexpr std::array<std::array<std::size_t, 3>, 20> Faces{{
            {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
            {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}
        }};

        void drawClod(const Vector3 middle, const float size, const float spin, const int seed, const Color color) {
            const Matrix turn = MatrixRotateXYZ({spin, spin * 0.7f + static_cast<float>(seed), spin * 1.3f});
            std::array<Vector3, Corners.size()> normals, corners;
            std::array<Color, Corners.size()> colors;
            for (std::size_t i = 0; i < Corners.size(); ++i) {
                const float dent = hash01(seed, static_cast<int>(i), 1301);
                normals[i] = Vector3Transform(Corners[i], turn);
                corners[i] = Vector3Add(middle, Vector3Scale(normals[i], size * (0.6f + 0.6f * dent)));
                colors[i] = shade(color, 0.55f + 0.9f * dent);
            }
            for (const auto &face: Faces) {
                for (const std::size_t corner: face) {
                    rlColor4ub(colors[corner].r, colors[corner].g, colors[corner].b, 255);
                    rlNormal3f(normals[corner].x, normals[corner].y, normals[corner].z);
                    rlVertex3f(corners[corner].x, corners[corner].y, corners[corner].z);
                }
            }
        }
    }

    void Clods::update(const float deltaTime) {
        for (Clod &clod: m_clods) {
            clod.age += deltaTime;
        }
        std::erase_if(m_clods, [](const Clod &clod) { return clod.age > clod.life; });
    }

    void Clods::throwFrom(const TrailStep &step, const Terrain &terrain) {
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
                .life = TrailStep::Duration - 1.2f * roll(4),
                .seed = seed,
                .color = shade({74, 53, 38, 255}, 0.7f + 0.6f * roll(5))
            });
        }
    }

    void Clods::draw(const render::FrameView &view) const {
        view.lighting.beginShapes();
        rlBegin(RL_TRIANGLES);
        for (const Clod &clod: m_clods) {
            if (clod.size < 0.0011f * Vector3Distance(view.camera.position, clod.rest) || !view.lighting.sees(clod.rest, 0.5f)) {
                continue;
            }
            const float time = std::min(clod.age, clod.air);
            Vector3 place = Vector3Lerp(clod.start, clod.rest, time / clod.air);
            place.y += 4.9f * time * (clod.air - time);
            const float left = 1.0f - render::ramp(clod.age, clod.life - 0.9f, clod.life);
            drawClod(place, clod.size * left, 9.0f * time + static_cast<float>(clod.seed % 7), clod.seed, clod.color);
        }
        rlEnd();
        view.lighting.endShapes();
    }
}
