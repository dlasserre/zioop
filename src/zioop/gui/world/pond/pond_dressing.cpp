#include "zioop/gui/world/pond/pond_dressing.hpp"

#include <raymath.h>

#include "zioop/gui/world/noise.hpp"
#include "zioop/gui/world/pond/pond_impacts.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float MODEL_SCALE = 0.1f;

        class Dresser {
        public:
            Dresser(const PondBasin &basin, const PondBasin::Heights &ground) : m_basin(basin), m_ground(ground) {}

            [[nodiscard]] PondDressing dress() {
                placeLandmarks();
                floatLilies();
                plantReeds();
                surround();
                return std::move(m_dressing);
            }

        private:
            [[nodiscard]] float random() { return hash01(m_seed++, 11, 977); }

            [[nodiscard]] Vector3 on(const float x, const float z) const {
                const Vector2 p = m_basin.toWorld(x, z);
                return {p.x, m_ground(p.x, p.y), p.y};
            }

            [[nodiscard]] Vector3 afloat(const float x, const float z, const float above) const {
                const Vector2 p = m_basin.toWorld(x, z);
                return {p.x, m_basin.level() + above, p.y};
            }

            void placeLandmarks();

            void floatLilies();

            void plantReeds();

            void surround();

            const PondBasin &m_basin;
            const PondBasin::Heights &m_ground;
            PondDressing m_dressing;
            int m_seed{0};
        };

        void Dresser::placeLandmarks() {
            const Vector2 cliff = m_basin.toWorld(0.0f, 0.0f);
            m_dressing.still.push_back({PondItem::Cliff, {cliff.x, m_basin.level() - PondBasin::WATERLINE, cliff.y}, MODEL_SCALE, PondBasin::ANGLE, 0.0f});

            Vector3 spot = on(-0.40f, 2.20f);
            spot.y -= 0.02f;
            m_dressing.still.push_back({PondItem::Wreck, spot, 0.118f, PondBasin::ANGLE + 62.0f * DEG2RAD, 0.0f});
            spot = on(1.40f, 2.55f);
            spot.y -= 0.03f;
            m_dressing.still.push_back({PondItem::Chest, spot, 0.078f, PondBasin::ANGLE + 0.35f, 0.0f});
        }

        void Dresser::floatLilies() {
            const Vector2 low{PondBasin::CENTER.x - PondBasin::HALF.x - 0.75f, PondBasin::CENTER.y - PondBasin::HALF.y - 0.4f};
            const Vector2 high{PondBasin::CENTER.x + PondBasin::HALF.x + 0.75f, PondBasin::CENTER.y + PondBasin::HALF.y + 0.75f};
            std::vector<Vector3> taken;
            for (int i = 0; i < 1400 && taken.size() < 62; ++i) {
                const float x = Lerp(low.x, high.x, random()), z = Lerp(low.y, high.y, random());
                const int kind = static_cast<int>(random() * 3.0f);
                const float scale = 0.075f + 0.045f * random();
                const float radius = scale * std::array{1.55f, 1.25f, 0.95f}[kind];
                const float shore = m_basin.shoreAt({x, z}), turn = random() * 2.0f * PI, phase = random() * 2.0f * PI;
                const bool splashed = std::ranges::any_of(POND_IMPACTS, [&](const Vector3 &impact) {
                    return std::hypot(x - impact.x, z - impact.y) < 0.75f + 0.65f * impact.z;
                });
                const float raft = valueNoise(x * 1.15f + 70.0f, z * 1.15f + 70.0f, 61);
                const bool overlaps = std::ranges::any_of(taken, [&](const Vector3 &other) {
                    return std::hypot(x - other.x, z - other.y) < (radius + other.z) * 0.93f;
                });
                if (shore > -radius - 0.03f || shore < -1.25f || raft < 0.50f + 0.13f * smoothClamped((-shore - 0.4f) / 0.8f) || splashed || overlaps) {
                    continue;
                }
                taken.push_back({x, z, radius});
                m_dressing.floating.push_back({variantOf(PondItem::PadLarge, kind), afloat(x, z, 0.008f), scale, turn, phase});
                if (taken.size() % 5 == 2) {
                    const auto flower = variantOf(PondItem::LotusPink, static_cast<int>(taken.size() / 5) % 3);
                    const Vector2 p = {m_dressing.floating.back().position.x + std::cos(turn) * radius * 0.8f, m_dressing.floating.back().position.z - std::sin(turn) * radius * 0.8f};
                    m_dressing.floating.push_back({flower, {p.x, m_basin.level() + 0.004f, p.y}, 0.115f, turn, phase});
                }
            }
        }

        void Dresser::plantReeds() {
            for (const float degrees: {-14.0f, -3.0f, 9.0f, 21.0f, 36.0f, 128.0f, 143.0f, 155.0f, 168.0f, 181.0f, 193.0f}) {
                const float angle = (degrees + 5.0f * (random() - 0.5f)) * DEG2RAD;
                float reach = 0.4f;
                while (reach < 1.4f && m_basin.shoreAt({PondBasin::CENTER.x + std::cos(angle) * PondBasin::HALF.x * reach, PondBasin::CENTER.y + std::sin(angle) * PondBasin::HALF.y * reach}) < -0.10f) {
                    reach += 0.01f;
                }
                const float x = PondBasin::CENTER.x + std::cos(angle) * PondBasin::HALF.x * reach, z = PondBasin::CENTER.y + std::sin(angle) * PondBasin::HALF.y * reach;
                const bool front = degrees > 30.0f && degrees < 150.0f;
                m_dressing.still.push_back({variantOf(PondItem::ReedA, static_cast<int>(random() * 3.0f)),
                                   afloat(x, z, -0.02f), (front ? 0.045f : 0.062f) + 0.02f * random(), random() * 2.0f * PI, 0.0f});
            }
        }

        void Dresser::surround() {
            for (int i = 0; i < 46; ++i) {
                const float angle = (static_cast<float>(i) + random()) / 46.0f * 2.0f * PI;
                const float reach = 0.90f + 0.20f * random();
                const float x = PondBasin::CENTER.x + std::cos(angle) * PondBasin::HALF.x * reach, z = PondBasin::CENTER.y + std::sin(angle) * PondBasin::HALF.y * reach;
                const float size = random();
                if (z > 0.7f && valueNoise(angle * 3.0f + 5.0f, 0.5f, 67) > 0.30f) {
                    Vector3 p = on(x, z);
                    p.y -= 0.02f;
                    m_dressing.surroundings.push_back({p, 0.07f + 0.24f * size * size * size, random() * 2.0f * PI});
                }
            }
            for (const Vector2 p: {Vector2{-1.75f, 1.35f}, {0.95f, 1.55f}, {0.55f, 3.05f}, {-1.6f, 2.7f}, {1.85f, 2.0f}}) {
                m_dressing.surroundings.push_back({on(p.x, p.y), 0.10f + 0.10f * random(), random() * 2.0f * PI});
            }
            for (const Vector2 p: {Vector2{0.02f, -2.72f}, {0.52f, -2.70f}, {0.27f, -2.95f}, {-0.22f, -2.3f}, {0.62f, -2.25f}}) {
                m_dressing.surroundings.push_back({on(p.x, p.y), 0.24f + 0.16f * random(), random() * 2.0f * PI});
            }
            for (const Vector3 p: {Vector3{-3.35f, -0.35f, 0.42f}, {3.30f, -0.40f, 0.40f}, {-4.0f, 0.1f, 0.26f}, {3.85f, 0.0f, 0.28f},
                                   {-0.35f, 0.12f, 0.42f}, {-0.85f, 0.18f, 0.40f}, {0.15f, 0.02f, 0.40f}}) {
                m_dressing.surroundings.push_back({on(p.x, p.y), p.z, random() * 2.0f * PI});
            }
            for (const Vector3 p: {Vector3{-2.25f, -1.30f, 0.46f}, {2.20f, -1.45f, 0.46f}, {-2.70f, -0.95f, 0.44f}, {2.80f, -1.05f, 0.44f}, {-3.45f, -1.35f, 0.50f}, {3.45f, -1.40f, 0.48f},
                                   {-2.6f, -2.1f, 0.46f}, {2.45f, -2.3f, 0.48f}, {-3.6f, -0.75f, 0.38f}, {3.75f, -0.75f, 0.38f}, {-1.1f, -2.6f, 0.36f}, {1.15f, -2.7f, 0.38f}}) {
                m_dressing.surroundings.push_back({on(p.x, p.y), p.z, random() * 2.0f * PI, true});
            }
        }
    }

    PondDressing dressPond(const PondBasin &basin, const PondBasin::Heights &ground) {
        return Dresser(basin, ground).dress();
    }
}
