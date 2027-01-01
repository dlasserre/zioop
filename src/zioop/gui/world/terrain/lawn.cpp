#include "zioop/gui/world/terrain/lawn.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr int PatchSize = 2;
        constexpr int TuftsPerCell = 30;
        constexpr int BladesPerTuft = 26;
        constexpr int ShortBladesPerCell = 900;
        constexpr float LawnLength = 0.17f;
        constexpr int LawnBladesPerCell = 2200;
        constexpr float LawnLight = 1.75f;
        constexpr int PatchCells = PatchSize * PatchSize;
        constexpr int Quads = PatchSize * Ground::Resolution;
        constexpr int Side = Quads + 1;

        Color greenAt(const float warmth, const float light) {
            constexpr Vector3 deep{36.0f, 68.0f, 30.0f}, fresh{72.0f, 102.0f, 38.0f}, pale{118.0f, 126.0f, 60.0f};
            const float t = Clamp(warmth, 0.0f, 1.0f) * 2.0f;
            return shade(t < 1.0f ? Vector3Lerp(deep, fresh, t) : Vector3Lerp(fresh, pale, t - 1.0f), light);
        }

        class LawnPatch {
        public:
            LawnPatch(const Ground &field, const Scenery &scenery, int cx0, int cz0);

            void sow(Grass &grass);

        private:
            struct Soil {
                float height;
                Vector2 slope;
                float meadow;
                float tall;
                float dry;
                float room;
                float length;
            };
            struct Tuft {
                Vector2 center;
                Soil ground;
                float height;
                float angle;
                float spread;
                float warmth;
            };

            void survey();

            [[nodiscard]] float random();

            [[nodiscard]] std::optional<std::pair<Vector2, Soil>> pick();

            [[nodiscard]] std::vector<Tuft> growTufts();

            void addTuftBlade(const Tuft &tuft, std::vector<Blade> &blades);

            void addLooseBlade(int order, std::vector<Blade> &blades);

            const Ground &m_field;
            Vector2 m_origin;
            Vector2 m_middle;
            Vector2 m_limit;
            std::vector<Scenery::Footprint> m_obstacles;
            std::minstd_rand m_engine;
            std::array<Soil, Side * Side> m_grid{};
            bool m_empty{true};
            bool m_lawn{false};
            float m_lowest{std::numeric_limits<float>::max()};
            float m_highest{std::numeric_limits<float>::lowest()};
        };

        LawnPatch::LawnPatch(const Ground &field, const Scenery &scenery, const int cx0, const int cz0)
            : m_field(field),
              m_origin{static_cast<float>(cx0) - 0.5f, static_cast<float>(cz0) - 0.5f},
              m_middle{m_origin.x + PatchSize * 0.5f, m_origin.y + PatchSize * 0.5f},
              m_limit{
                  std::min(static_cast<float>(PatchSize), static_cast<float>(field.width()) + Ground::Margin - 0.5f - m_origin.x),
                  std::min(static_cast<float>(PatchSize), static_cast<float>(field.height()) + Ground::Margin - 0.5f - m_origin.y)
              },
              m_obstacles(scenery.footprintsAround(m_middle, PatchSize)),
              m_engine(1u + static_cast<unsigned>(hash01(cx0, cz0, 907) * 1.0e6f)) {
            survey();
        }

        void LawnPatch::survey() {
            for (int j = 0; j < Side; ++j) {
                for (int i = 0; i < Side; ++i) {
                    const float x = m_origin.x + static_cast<float>(i) / Ground::Resolution;
                    const float z = m_origin.y + static_cast<float>(j) / Ground::Resolution;
                    const float height = m_field.heightAt(x, z);
                    const Vector3 normal = m_field.normalAt(x, z);
                    const float meadow = m_field.meadowAt(x, z, Ground::bareness(height, normal) * 0.7f);
                    m_grid[j * Side + i] = {
                        height, {normal.x, normal.z}, meadow,
                        smooth(Clamp((fbm(x * 0.55f + 210.0f, z * 0.55f + 210.0f) - 0.3f) / 0.4f, 0.0f, 1.0f)),
                        fbm(x * 0.30f + 340.0f, z * 0.30f + 340.0f),
                        1.0f,
                        Lerp(LawnLength, 1.0f, smooth(Clamp((m_field.outsideDistance(x, z) - 0.15f) / 1.1f, 0.0f, 1.0f)))
                    };
                    m_lowest = std::min(m_lowest, height);
                    m_highest = std::max(m_highest, height);
                    m_empty = m_empty && meadow < 0.05f;
                    m_lawn = m_lawn || m_grid[j * Side + i].length < 0.5f;
                }
            }
        }

        float LawnPatch::random() {
            return static_cast<float>(m_engine() - 1u) / static_cast<float>(std::minstd_rand::modulus - 1u);
        }

        std::optional<std::pair<Vector2, LawnPatch::Soil>> LawnPatch::pick() {
            const Vector2 local{random() * PatchSize, random() * PatchSize};
            if (local.x > m_limit.x || local.y > m_limit.y) {
                return std::nullopt;
            }
            const float u = local.x * Ground::Resolution, v = local.y * Ground::Resolution;
            const int i = std::min(static_cast<int>(u), Quads - 1);
            const int j = std::min(static_cast<int>(v), Quads - 1);
            const float tx = u - static_cast<float>(i);
            const float tz = v - static_cast<float>(j);
            const Soil &a = m_grid[j * Side + i], &b = m_grid[j * Side + i + 1];
            const Soil &c = m_grid[(j + 1) * Side + i], &d = m_grid[(j + 1) * Side + i + 1];
            const float wa = (1.0f - tx) * (1.0f - tz), wb = tx * (1.0f - tz), wc = (1.0f - tx) * tz, wd = tx * tz;

            Soil ground{
                a.height * wa + b.height * wb + c.height * wc + d.height * wd,
                {
                    a.slope.x * wa + b.slope.x * wb + c.slope.x * wc + d.slope.x * wd,
                    a.slope.y * wa + b.slope.y * wb + c.slope.y * wc + d.slope.y * wd
                },
                a.meadow * wa + b.meadow * wb + c.meadow * wc + d.meadow * wd,
                a.tall * wa + b.tall * wb + c.tall * wc + d.tall * wd,
                a.dry * wa + b.dry * wb + c.dry * wc + d.dry * wd,
                1.0f,
                a.length * wa + b.length * wb + c.length * wc + d.length * wd
            };
            if (random() > ground.meadow * 4.0f) {
                return std::nullopt;
            }

            const Vector2 spot{m_origin.x + local.x, m_origin.y + local.y};
            if (m_field.island().outline().inside(spot.x, spot.y) < 0.03f) {
                return std::nullopt;
            }
            float clearance = 1.0f;
            for (const auto &obstacle: m_obstacles) {
                clearance = std::min(clearance, Scenery::distanceTo(obstacle, spot) - obstacle.radius * 0.75f);
            }
            if (clearance < 0.0f) {
                return std::nullopt;
            }
            ground.room = Lerp(0.5f, 1.0f, std::min(clearance / 0.4f, 1.0f));
            return std::pair{spot, ground};
        }

        std::vector<LawnPatch::Tuft> LawnPatch::growTufts() {
            std::vector<Tuft> tufts;
            tufts.reserve(PatchCells * TuftsPerCell);
            for (int k = 0; k < PatchCells * TuftsPerCell; ++k) {
                if (const auto found = pick()) {
                    const auto &[spot, ground] = *found;
                    tufts.push_back({
                        .center = spot,
                        .ground = ground,
                        .height = Grass::Height * ground.length * (0.7f + 0.6f * ground.tall) * ground.room * (0.7f + 0.5f * random())
                                  * Lerp(0.55f, 1.0f, std::min(ground.meadow * 1.3f, 1.0f)),
                        .angle = random() * 2.0f * PI,
                        .spread = 0.035f + 0.05f * random(),
                        .warmth = ground.dry * 0.8f + (random() - 0.5f) * 0.45f
                    });
                }
            }
            return tufts;
        }

        void LawnPatch::addTuftBlade(const Tuft &tuft, std::vector<Blade> &blades) {
            const float around = random() * 2.0f * PI;
            const float out = std::sqrt(random());
            const Vector2 offset{std::cos(around) * out * tuft.spread, std::sin(around) * out * tuft.spread};
            const Vector2 slope = tuft.ground.slope;
            const float drop = (slope.x * offset.x + slope.y * offset.y)
                               / std::sqrt(std::max(0.1f, 1.0f - slope.x * slope.x - slope.y * slope.y));

            Blade blade{
                .root = {tuft.center.x + offset.x, tuft.ground.height - drop - 0.006f, tuft.center.y + offset.y},
                .height = tuft.height * (0.65f + 0.5f * random()) * (1.1f - 0.3f * out),
                .angle = random() < 0.75f ? around + (random() - 0.5f) * 1.2f : tuft.angle + random() - 0.5f,
                .bend = 0.12f + 0.45f * out * random() + 0.25f * random(),
                .width = (0.0032f + 0.0028f * random()) * Lerp(0.70f, 1.0f, tuft.ground.length),
                .seed = random(),
                .slope = slope,
                .tone = greenAt(tuft.warmth + (random() - 0.5f) * 0.25f, (0.88f + 0.24f * random()) * Lerp(LawnLight, 1.0f, tuft.ground.length))
            };

            const float roll = random();
            const bool open = tuft.ground.room > 0.8f && tuft.ground.length > 0.6f;
            if (roll < 0.03f + 0.09f * tuft.ground.dry) {
                blade.tone = shade({140.0f, 126.0f, 70.0f}, 0.8f + 0.3f * random());
            } else if (open && roll > 0.985f - 0.02f * tuft.ground.dry) {
                blade.height = tuft.height * (1.35f + 0.35f * random());
                blade.bend = 0.12f + 0.2f * random();
                blade.width = 0.0032f;
                blade.tone = shade({150.0f, 142.0f, 80.0f}, 0.9f + 0.2f * random());
                blade.tone.a = Blade::SeedHead;
                blades.push_back(blade);
                return;
            }
            blade.tone.a = Blade::Leaf;
            blades.push_back(blade);
        }

        void LawnPatch::addLooseBlade(const int order, std::vector<Blade> &blades) {
            const auto found = pick();
            if (!found) {
                return;
            }
            const auto &[spot, ground] = *found;
            if (order >= PatchCells * ShortBladesPerCell / BladesPerTuft && ground.length > 0.5f) {
                return;
            }
            Blade blade{
                .root = {spot.x, ground.height - 0.006f, spot.y},
                .height = Grass::Height * Lerp(0.18f, 1.0f, ground.length) * (0.35f + 0.4f * random()) * Lerp(0.6f, 1.0f, ground.room),
                .angle = random() * 2.0f * PI,
                .bend = 0.3f + 0.6f * random(),
                .width = (0.0038f + 0.0027f * random()) * Lerp(0.62f, 1.0f, ground.length),
                .seed = random(),
                .slope = ground.slope,
                .tone = greenAt(ground.dry * 0.8f + (random() - 0.5f) * 0.4f, (0.75f + 0.2f * random()) * Lerp(LawnLight, 1.0f, ground.length))
            };

            const float colony = valueNoise(spot.x * 0.7f + 610.0f, spot.y * 0.7f + 610.0f);
            if (ground.room > 0.7f && colony > 0.62f && random() < Lerp(0.014f, 0.035f, ground.length)) {
                const float family = valueNoise(spot.x * 0.25f + 820.0f, spot.y * 0.25f + 820.0f) + (random() - 0.5f) * 0.12f;
                blade.height = Grass::Height * Lerp(0.35f, 1.0f, ground.length) * (0.8f + 0.55f * random());
                blade.bend = 0.1f + 0.2f * random();
                blade.width = 0.0022f;
                blade.tone.a = Blade::Leaf;
                blades.push_back(blade);
                blade.width = 0.011f + 0.006f * random();
                blade.tone = family < 0.42f ? Color{238, 206, 74, 255}
                             : family < 0.58f ? Color{240, 238, 228, 255}
                             : Color{132, 88, 196, 255};
                blade.tone.a = Blade::Flower;
                blades.push_back(blade);
                return;
            }
            blade.tone.a = Blade::Leaf;
            blades.push_back(blade);
        }

        void LawnPatch::sow(Grass &grass) {
            if (m_empty) {
                return;
            }

            const auto tufts = growTufts();
            const int looseBlades = ShortBladesPerCell + (m_lawn ? LawnBladesPerCell : 0);
            std::vector<Blade> blades;
            blades.reserve(PatchCells * (TuftsPerCell * BladesPerTuft + looseBlades));
            for (int round = 0; round < BladesPerTuft; ++round) {
                for (const Tuft &tuft: tufts) {
                    addTuftBlade(tuft, blades);
                }
                for (int k = 0; k < PatchCells * looseBlades / BladesPerTuft; ++k) {
                    addLooseBlade(k, blades);
                }
            }

            const float middleHeight = (m_lowest + m_highest) * 0.5f + Grass::Height * 0.5f;
            const float radius = std::hypot(PatchSize * 0.72f, (m_highest - m_lowest) * 0.5f) + Grass::Height * 2.0f;
            grass.plant(blades, {m_middle.x, middleHeight, m_middle.y}, radius);
        }
    }

    void sowLawn(const Ground &ground, const Scenery &scenery, Grass &grass) {
        const int endX = static_cast<int>(ground.width()) + Ground::Margin;
        const int endZ = static_cast<int>(ground.height()) + Ground::Margin;
        for (int cz = -Ground::Margin; cz < endZ; cz += PatchSize) {
            for (int cx = -Ground::Margin; cx < endX; cx += PatchSize) {
                LawnPatch(ground, scenery, cx, cz).sow(grass);
            }
        }
    }
}
