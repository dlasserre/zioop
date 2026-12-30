#include "zioop/gui/render/effects/combat_effects.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/lightning.hpp"

import std;


namespace gui::render {
    namespace {
        using scene::Weapon;

        struct WeaponLook {
            Color color;
            Color deep; // Drawn under the light: it shows in front of a bright sky.
        };

        WeaponLook lookOf(const Weapon weapon) {
            switch (weapon) {
                case Weapon::Fire: return {{255, 150, 50, 255}, {225, 70, 5, 255}};
                case Weapon::Lightning: return {{80, 225, 255, 255}, {20, 90, 230, 255}};
                case Weapon::Iron: return {{255, 190, 95, 255}, {220, 95, 15, 255}};
                case Weapon::Glow: return {{255, 150, 140, 255}, {215, 35, 115, 255}};
                case Weapon::Claws: break;
            }
            return {{255, 95, 80, 255}, {175, 8, 14, 255}};
        }

        // One blow that has landed.
        struct Impact {
            Weapon weapon{};
            float level{1.0f};
            float age{};
            float height{};
            Vector3 feet{};
            Vector3 heart{};     // Where it hits the body, a little closer to the eye.
            Vector3 direction{};
            int seed{};
            std::vector<Vector3> points{}; // Places on the body, empty once it is dead.

            [[nodiscard]] float chance(const int k, const unsigned number) const { return hash01(seed + k * 31, k, number); }
        };

        std::vector<Impact> findImpacts(const FrameView &view) {
            std::vector<Impact> impacts;
            for (const scene::Blow &blow: view.scene.blows()) {
                if (blow.age < 0.0f) {
                    continue;
                }
                Impact impact{
                    .weapon = blow.weapon,
                    .level = static_cast<float>(std::clamp<std::size_t>(blow.level, 1, 4)),
                    .age = blow.age,
                    .height = blow.height,
                    .feet = blow.place,
                    .direction = blow.direction,
                    .seed = blow.seed
                };
                const auto victim = view.scene.motions().find(blow.victimId);
                if (victim != view.scene.motions().end()) {
                    impact.feet = victim->second.current;
                }
                impact.feet.y = view.terrain.heightAt(impact.feet.x, impact.feet.z);
                if (victim != view.scene.motions().end() && victim->second.body->detailed) {
                    impact.points = BonePlaces(view, victim->second, impact.feet);
                }
                const Vector3 middle = Vector3Add(impact.feet, {0.0f, blow.height * 0.55f, 0.0f});
                const Vector3 toEye = Vector3Normalize(Vector3Subtract(view.camera.position, middle));
                impact.heart = Vector3Add(middle, Vector3Add(Vector3Scale(toEye, blow.height * 0.30f),
                                                             Vector3Scale(blow.direction, -blow.height * 0.12f)));
                impacts.push_back(std::move(impact));
            }
            return impacts;
        }

        // Right and up, as the eye sees them.
        std::pair<Vector3, Vector3> screenAxes(const FrameView &view) {
            const Vector3 forward = Vector3Normalize(Vector3Subtract(view.camera.target, view.camera.position));
            const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, view.camera.up));
            return {right, Vector3CrossProduct(right, forward)};
        }

        // The feet dig into the ground: many small puffs run away close to it. Only with BLEND_ALPHA_PREMULTIPLY.
        void drawDust(const FrameView &view, const Impact &impact, const float night) {
            const int puffs = 34 + 14 * static_cast<int>(impact.level);
            for (int k = 0; k < puffs; ++k) {
                const float life = impact.age / (0.55f + 0.55f * impact.chance(k, 1201));
                if (life >= 1.0f) {
                    continue;
                }
                const float angle = impact.chance(k, 1213) * 2.0f * PI;
                const float far = (0.08f + 0.05f * impact.level) + (0.12f + 0.05f * impact.level) * std::sqrt(life) * (0.5f + impact.chance(k, 1217));
                Vector3 place = Vector3Add(impact.feet, Around(angle, far, 0.0f));
                place = Vector3Add(place, Vector3Scale(impact.direction, 0.05f * std::sqrt(life)));
                place.y = view.terrain.heightAt(place.x, place.z) + 0.025f + (0.05f + 0.08f * impact.chance(k, 1223)) * life;
                const float strength = 0.62f * std::min(life * 12.0f, 1.0f) * (1.0f - life) * (1.0f - life);
                const Vector3 tone = Vector3Scale(Vector3Lerp({0.86f, 0.73f, 0.55f}, {0.24f, 0.22f, 0.22f}, night),
                                                  strength * (0.80f + 0.35f * impact.chance(k, 1229)));
                DrawBillboard(view.camera, view.assets.glow(), place, 0.05f + 0.13f * life,
                              ColorFromNormalized({std::min(tone.x, 1.0f), std::min(tone.y, 1.0f), std::min(tone.z, 1.0f), strength}));
            }
        }

        // A small stone with eight faces, each one with its own light.
        void drawClod(const Vector3 middle, const float size, const float spin, const Color color) {
            const Vector3 right = Vector3Scale({std::cos(spin), 0.35f * std::sin(spin * 1.3f), std::sin(spin)}, size);
            const Vector3 front = Vector3Scale(Vector3Normalize(Vector3CrossProduct(right, {0.3f, 1.0f, 0.1f})), size * 0.75f);
            const Vector3 up = Vector3Scale(Vector3Normalize(Vector3CrossProduct(front, right)), size * 0.65f);
            rlBegin(RL_TRIANGLES);
            for (int face = 0; face < 8; ++face) {
                const std::array sides{(face & 1) != 0 ? 1.0f : -1.0f, (face & 2) != 0 ? 1.0f : -1.0f, (face & 4) != 0 ? 1.0f : -1.0f};
                const std::array offsets{Vector3Scale(right, sides[0]), Vector3Scale(up, sides[1]), Vector3Scale(front, sides[2])};
                const Vector3 out = Vector3Normalize(Vector3Add(Vector3Add(offsets[0], offsets[1]), offsets[2]));
                const float sun = std::max(0.0f, Vector3DotProduct(out, {0.45f, 0.80f, 0.40f}));
                const Color tone = ColorBrightness(color, -0.55f + 0.75f * sun);
                rlColor4ub(tone.r, tone.g, tone.b, tone.a);
                const bool turned = sides[0] * sides[1] * sides[2] < 0.0f; // Each face shows its outside.
                for (const std::size_t k: turned ? std::array<std::size_t, 3>{0, 2, 1} : std::array<std::size_t, 3>{0, 1, 2}) {
                    const Vector3 point = Vector3Add(middle, offsets[k]);
                    rlVertex3f(point.x, point.y, point.z);
                }
            }
            rlEnd();
        }

        // Clods of earth and blades of grass jump, then fall back.
        void drawClods(const FrameView &view, const Impact &impact, const float night) {
            const float fade = 1.0f - Ramp(impact.age, 0.75f, 1.05f);
            const int clods = 16 + 8 * static_cast<int>(impact.level);
            for (int k = 0; fade > 0.0f && k < clods; ++k) {
                const float angle = impact.chance(k, 1231) * 2.0f * PI;
                const float push = 0.35f + 0.55f * impact.chance(k, 1237);
                const float jump = 1.0f + 1.1f * impact.chance(k, 1249);
                Vector3 place = Vector3Add(impact.feet, Around(angle, 0.12f + push * impact.age, 0.03f + jump * impact.age - 2.6f * impact.age * impact.age));
                const float ground = view.terrain.heightAt(place.x, place.z) + 0.008f;
                place.y = std::max(place.y, ground);
                const bool grass = impact.chance(k, 1259) < 0.35f;
                const float shade = -0.45f * night + 0.20f * (impact.chance(k, 1277) - 0.5f);
                const Color tone = Fade(ColorBrightness(grass ? Color{128, 178, 62, 255} : Color{150, 104, 64, 255}, shade), fade);
                const float spin = angle + (place.y > ground ? impact.age * (9.0f + 9.0f * impact.chance(k, 1279)) : 0.0f);
                const float size = 0.7f + 0.8f * impact.chance(k, 1283);
                if (grass) {
                    DrawFlake(place, 0.014f * size, spin, tone);
                } else {
                    drawClod(place, 0.011f * size, spin, tone);
                }
            }
        }

        // A thin circle of light runs on the ground.
        void drawShock(const FrameView &view, const Impact &impact, const bool light) {
            const float wide = impact.age / 0.34f;
            if (wide >= 1.0f) {
                return;
            }
            const float radius = 0.10f + (0.20f + 0.04f * impact.level) * std::sqrt(wide);
            const auto [color, deep] = lookOf(impact.weapon);
            DrawGroundRing(view, impact.feet, radius, 0.075f * (1.0f - 0.6f * wide), Fade(light ? color : deep, 0.75f * (1.0f - wide)));
            if (light) {
                DrawGroundRing(view, impact.feet, radius, 0.022f, Fade(WHITE, 0.9f * (1.0f - wide)));
            }
        }

        // A star with long thin points, for an instant.
        void drawFlash(const FrameView &view, const Impact &impact, const bool light) {
            const float shine = 1.0f - Ramp(impact.age, 0.02f, 0.17f);
            if (shine <= 0.0f) {
                return;
            }
            const auto [right, up] = screenAxes(view);
            const auto [color, deep] = lookOf(impact.weapon);
            const float size = impact.height * (0.26f + 0.05f * impact.level) * (0.6f + 0.4f * Ramp(impact.age, 0.0f, 0.05f));
            for (int k = 0; k < 6; ++k) {
                const float angle = PI * static_cast<float>(k) / 6.0f + 0.35f * impact.chance(k, 1289);
                const Vector3 way = Vector3Scale(Vector3Add(Vector3Scale(right, std::cos(angle)), Vector3Scale(up, std::sin(angle))),
                                                 size * (0.55f + 0.75f * impact.chance(k, 1291)));
                const std::array points{Vector3Subtract(impact.heart, way), impact.heart, Vector3Add(impact.heart, way)};
                const float width = size * 0.20f * shine;
                DrawBand(view, points, std::array{0.0f, width, 0.0f}, Fade(light ? color : deep, light ? 1.0f : 0.7f));
                if (light) {
                    DrawBand(view, points, std::array{0.0f, width * 0.45f, 0.0f}, WHITE);
                }
            }
            if (light) {
                DrawGlow(view, impact.heart, size * 1.3f, color, 0.55f * shine);
            }
        }

        // Three claws go through the air: each one draws a thin crescent.
        void drawSlashes(const FrameView &view, const Impact &impact, const bool light) {
            const float drawn = Ramp(impact.age, -0.03f, 0.09f);
            const float shine = 1.0f - Ramp(impact.age, 0.12f, 0.34f);
            if (shine <= 0.0f) {
                return;
            }
            const auto [right, up] = screenAxes(view);
            const auto [color, deep] = lookOf(impact.weapon);
            const float side = impact.chance(0, 1297) < 0.5f ? -1.0f : 1.0f;
            const float size = impact.height * (0.33f + 0.05f * impact.level);
            const Vector3 middle = Vector3Add(impact.heart, Vector3Scale(impact.direction, impact.height * 0.24f));
            constexpr int steps = 18;
            for (int claw = 0; claw < 3; ++claw) {
                const float away = static_cast<float>(claw) - 1.0f;
                std::vector<Vector3> points;
                std::vector<float> widths;
                for (int k = 0; k <= steps; ++k) {
                    const float t = static_cast<float>(k) / steps * drawn; // The end of the line follows the claw.
                    const float along = 1.0f - 2.0f * t;
                    const float x = side * (along * 0.62f + away * 0.26f);
                    const float y = along * 0.80f - away * 0.13f;
                    const float bend = side * 0.38f * (0.66f - along * along);
                    points.push_back(Vector3Add(middle, Vector3Add(Vector3Scale(right, size * (x + bend)), Vector3Scale(up, size * y))));
                    const float part = static_cast<float>(k) / steps;
                    widths.push_back(size * 0.24f * std::pow(std::sin(PI * std::pow(part, 1.6f)), 0.8f) * shine * (1.0f - 0.22f * std::abs(away)));
                }
                DrawBand(view, points, widths, Fade(light ? color : deep, light ? shine : 0.85f * shine));
                if (light) {
                    std::ranges::for_each(widths, [](float &width) { width *= 0.42f; });
                    DrawBand(view, points, widths, Fade(Color{255, 240, 225, 255}, shine));
                }
            }
        }

        // Small splinters torn off by the claws.
        void drawSplinters(const FrameView &view, const Impact &impact) {
            const auto [right, up] = screenAxes(view);
            for (int k = 0; k < 10 + 5 * static_cast<int>(impact.level); ++k) {
                const float life = impact.age / (0.35f + 0.35f * impact.chance(k, 1301));
                if (life >= 1.0f) {
                    continue;
                }
                const float angle = impact.chance(k, 1303) * 2.0f * PI;
                const float push = impact.height * (0.9f + 1.3f * impact.chance(k, 1307)) * impact.age;
                Vector3 place = Vector3Add(impact.heart, Vector3Add(Vector3Scale(right, std::cos(angle) * push), Vector3Scale(up, std::sin(angle) * push)));
                place = Vector3Add(place, Vector3Scale(impact.direction, push * 0.7f));
                place.y += 0.5f * impact.age - 2.2f * impact.age * impact.age;
                DrawFlake(place, 0.012f * (1.0f - 0.6f * life), angle + impact.age * 14.0f, Fade(Color{190, 16, 20, 255}, 1.0f - life * life));
            }
        }

        // Place number k where the body still burns or crackles.
        std::optional<Vector3> sore(const Impact &impact, const int k) {
            if (impact.points.empty()) {
                return {};
            }
            for (int attempt = 0; attempt < 6; ++attempt) {
                const float chance = impact.chance(k * 7 + attempt, 1319) * 0.999f;
                const Vector3 point = impact.points[static_cast<std::size_t>(chance * static_cast<float>(impact.points.size()))];
                const float up = (point.y - impact.feet.y) / impact.height;
                if (up > 0.30f && up < 0.80f) {
                    return point;
                }
            }
            return {};
        }

        // Fire still licks the skin for a moment. Only between beginFlames and endFlames.
        void drawLickingFlames(const FrameView &view, const Impact &impact) {
            for (int k = 0; k < 3 + static_cast<int>(impact.level); ++k) {
                const float strength = Wave(impact.age, 0.02f, 0.18f, 0.5f + 0.4f * impact.chance(k, 1321), 1.0f + 0.5f * impact.chance(k, 1327));
                const auto point = strength > 0.0f ? sore(impact, k) : std::nullopt;
                if (point) {
                    const float length = impact.height * (0.22f + 0.05f * impact.level) * (0.45f + 0.55f * strength);
                    DrawFlame(view, view.terrain.torchFire(), Vector3Subtract(*point, {0.0f, length * 0.2f, 0.0f}), {0.0f, length, 0.0f},
                              length * 0.75f, impact.seed + k, strength);
                }
            }
        }

        // What remains of the storm jumps from one place of the body to another.
        void drawLeftArcs(const Lightning &lightning, const Impact &impact) {
            const float strength = Wave(impact.age, 0.0f, 0.05f, 0.45f, 1.15f);
            const int beat = static_cast<int>(impact.age * 13.0f);
            for (int k = 0; strength > 0.0f && k < 2 + static_cast<int>(impact.level); ++k) {
                const auto from = sore(impact, k + beat * 17), to = sore(impact, k + beat * 17 + 90);
                if (from && to && impact.chance(k + beat, 1361) < 0.5f + 0.5f * strength) {
                    lightning.arc(*from, *to, impact.height * 0.035f, 0.55f, impact.seed + 37 * k, strength);
                }
            }
        }

        // The hot dent smokes.
        void drawDentSteam(const FrameView &view, const Impact &impact, const float night) {
            for (int k = 0; k < 9; ++k) {
                const float life = (impact.age - 0.12f - 0.09f * static_cast<float>(k)) / 0.7f;
                if (life > 0.0f && life < 1.0f) {
                    const Vector3 place = Vector3Add(impact.heart, {0.05f * std::sin(static_cast<float>(k) * 2.1f + life * 3.0f),
                                                                    impact.height * 0.8f * life, 0.05f * life});
                    DrawSteam(view, place, impact.height * (0.10f + 0.28f * life), 0.38f * std::min(life * 6.0f, 1.0f) * (1.0f - life), night);
                }
            }
        }

        // A thin petal of light: a clear middle and a bright edge, seen from both sides.
        void drawPetal(const std::vector<Vector3> &points, const std::vector<float> &widths, const float angle, const Color color) {
            constexpr std::array<float, 7> across{-1.0f, -0.93f, -0.82f, 0.0f, 0.82f, 0.93f, 1.0f};
            constexpr std::array<float, 7> light{0.0f, 1.0f, 0.34f, 0.16f, 0.34f, 1.0f, 0.0f};
            const Vector3 side = Around(angle + 0.5f * PI, 0.5f, 0.0f), inside = Around(angle, -0.12f, 0.05f);
            const auto corner = [&](const std::size_t i, const std::size_t k) {
                const Vector3 bend = Vector3Add(Vector3Scale(side, across[k]), Vector3Scale(inside, across[k] * across[k]));
                const Vector3 point = Vector3Add(points[i], Vector3Scale(bend, widths[i]));
                rlColor4ub(color.r, color.g, color.b, static_cast<unsigned char>(static_cast<float>(color.a) * light[k]));
                rlVertex3f(point.x, point.y, point.z);
            };
            rlBegin(RL_QUADS);
            for (std::size_t i = 0; i + 1 < points.size(); ++i) {
                for (std::size_t k = 0; k + 1 < across.size(); ++k) {
                    corner(i, k), corner(i, k + 1), corner(i + 1, k + 1), corner(i + 1, k);
                    corner(i + 1, k), corner(i + 1, k + 1), corner(i, k + 1), corner(i, k);
                }
            }
            rlEnd();
        }

        // A big flower of light opens around the victim: pink petals outside, golden ones inside.
        void drawBloom(const FrameView &view, const Impact &impact, const bool light) {
            const float open = Ramp(impact.age, 0.0f, 0.26f);
            const float shine = 1.0f - Ramp(impact.age, 0.38f, 0.90f);
            if (shine <= 0.0f) {
                return;
            }
            const int petals = 5 + static_cast<int>(impact.level);
            const float size = impact.height * (0.62f + 0.12f * impact.level);
            constexpr int steps = 14;
            for (const bool inner: {false, true}) {
                const Color color = inner ? LanternGold : LanternPink;
                for (int k = 0; k < petals; ++k) {
                    const float angle = (static_cast<float>(k) + (inner ? 0.5f : 0.0f)) * 2.0f * PI / static_cast<float>(petals) +
                                        impact.chance(0, 1567) * 6.0f + 0.5f * impact.age;
                    std::vector<Vector3> points;
                    std::vector<float> widths;
                    for (int step = 0; step <= steps; ++step) {
                        const float t = static_cast<float>(step) / steps;
                        // Closed, a petal stands up. Open, it leans outside and its tip bends down.
                        const float lean = (inner ? 0.62f : 1.0f) * open;
                        const float far = size * (0.18f + lean * 0.75f * std::pow(t, 0.8f));
                        const float up = size * (inner ? 1.0f : 0.72f) * (0.35f + 0.65f * open) * std::sin(t * (1.45f + 0.55f * lean));
                        points.push_back(Vector3Add(impact.feet, Around(angle, far, 0.02f + up)));
                        widths.push_back(size * (inner ? 0.36f : 0.52f) * std::pow(std::sin(PI * std::pow(t, 0.75f)), 0.8f) * (0.4f + 0.6f * open));
                    }
                    drawPetal(points, widths, angle, light ? Fade(color, 0.85f * shine) : Fade(lookOf(impact.weapon).deep, 0.75f * shine));
                    if (light) {
                        // The vein in the middle.
                        std::ranges::for_each(widths, [](float &width) { width *= 0.09f; });
                        DrawBand(view, points, widths, Fade(color, 0.8f * shine));
                    }
                }
            }
        }

        // Golden pollen leaves the flower and climbs slowly.
        void drawPollen(const FrameView &view, const Impact &impact) {
            for (int k = 0; k < 16 + 12 * static_cast<int>(impact.level); ++k) {
                const float life = (impact.age - 0.03f - 0.25f * impact.chance(k, 1571)) / (0.6f + 0.6f * impact.chance(k, 1579));
                if (life <= 0.0f || life >= 1.0f) {
                    continue;
                }
                const float angle = impact.chance(k, 1583) * 2.0f * PI + 1.6f * life;
                const float far = impact.height * (0.25f + (0.35f + 0.12f * impact.level) * std::sqrt(life) * (0.4f + impact.chance(k, 1597)));
                const float up = impact.height * (0.15f + 0.45f * impact.chance(k, 1601) + 0.95f * life);
                const Vector3 place = Vector3Add(impact.feet, Around(angle, far, up));
                const float shine = std::min(life * 8.0f, 1.0f) * (1.0f - life);
                DrawGlow(view, place, 0.050f, k % 3 == 2 ? LanternPink : LanternGold, 1.1f * shine);
                DrawGlow(view, place, 0.018f, WHITE, 1.4f * shine);
            }
        }

        // One monster that drinks magic water.
        struct Bath {
            float age{};
            float height{};
            float radius{};
            Vector3 feet{};
            int seed{};
        };

        constexpr Color Water{70, 225, 215, 255};
        constexpr Color DeepWater{10, 120, 165, 255};
        constexpr Color Foam{225, 255, 245, 255};

        std::vector<Bath> findBaths(const FrameView &view) {
            std::vector<Bath> baths;
            for (const scene::Care &care: view.scene.cares()) {
                const auto &motion = view.scene.motions().at(care.id);
                const float height = motion.body->height * motion.growth;
                baths.push_back({
                    .age = care.age,
                    .height = height,
                    .radius = std::max(0.17f, height * 0.42f),
                    .feet = {motion.current.x, view.terrain.heightAt(motion.current.x, motion.current.z), motion.current.z},
                    .seed = static_cast<int>(care.id) * 113
                });
            }
            return baths;
        }

        // Two ribbons of water climb around the body.
        void drawRibbons(const FrameView &view, const Bath &bath, const bool light) {
            constexpr int steps = 40;
            const float head = Ramp(bath.age, 0.05f, 1.05f);       // They climb,
            const float tail = Ramp(bath.age, 0.70f, 1.65f);       // then leave by the top.
            if (tail >= head) {
                return;
            }
            for (int ribbon = 0; ribbon < 2; ++ribbon) {
                std::vector<Vector3> points;
                std::vector<float> widths;
                for (int k = 0; k <= steps; ++k) {
                    const float part = static_cast<float>(k) / steps;
                    const float up = tail + (head - tail) * part;
                    const float angle = up * 9.0f - bath.age * 2.6f + PI * static_cast<float>(ribbon) + static_cast<float>(bath.seed);
                    const float radius = bath.radius * (1.15f - 0.55f * up) * (1.0f + 0.05f * std::sin(up * 21.0f - bath.age * 9.0f));
                    points.push_back(Vector3Add(bath.feet, Around(angle, radius, 0.03f + bath.height * 1.25f * up)));
                    const float ripple = 0.85f + 0.15f * std::sin(up * 34.0f + bath.age * 12.0f);
                    widths.push_back(bath.height * 0.15f * ripple * std::pow(std::sin(PI * std::clamp(part, 0.0f, 1.0f)), 0.55f));
                }
                if (!light) {
                    DrawBand(view, points, widths, Fade(DeepWater, 0.85f));
                    continue;
                }
                DrawBand(view, points, widths, Fade(Water, 0.60f));
                std::ranges::for_each(widths, [](float &width) { width *= 0.24f; });
                DrawBand(view, points, widths, Fade(Foam, 0.95f));
            }
        }

        void drawBath(const FrameView &view, const Bath &bath, const float night) {
            // The water spreads on the ground in three circles.
            for (int k = 0; k < 3; ++k) {
                const float wide = (bath.age - 0.22f * static_cast<float>(k)) / 0.9f;
                if (wide > 0.0f && wide < 1.0f) {
                    DrawGroundRing(view, bath.feet, bath.radius * (0.5f + 1.5f * std::sqrt(wide)), 0.035f, Fade(Water, 0.95f * (1.0f - wide)));
                }
            }
            const Vector3 heart = Vector3Add(bath.feet, {0.0f, bath.height * 0.5f, 0.0f});
            DrawGlow(view, heart, bath.height * 2.0f, Water, (0.10f + 0.20f * night) * Wave(bath.age, 0.1f, 0.7f, 1.2f, 1.9f));
            // Drops: a round body and a small bright point.
            for (int k = 0; k < 34; ++k) {
                const auto chance = [&](const unsigned number) { return hash01(bath.seed + k, k, number); };
                const float life = (bath.age - 0.95f * chance(1367)) / (0.55f + 0.4f * chance(1373));
                if (life <= 0.0f || life >= 1.0f) {
                    continue;
                }
                const float angle = chance(1381) * 2.0f * PI + 3.0f * life;
                const Vector3 place = Vector3Add(bath.feet, Around(angle, bath.radius * (0.55f + 0.7f * chance(1399)),
                                                                   0.02f + bath.height * (0.7f + 0.9f * chance(1409)) * life));
                const float shine = std::min(life * 8.0f, 1.0f) * (1.0f - life * life);
                DrawGlow(view, place, 0.034f, Water, shine);
                DrawGlow(view, place, 0.013f, Foam, shine);
            }
            // The body is well again: it twinkles.
            const auto [right, up] = screenAxes(view);
            for (int k = 0; k < 7; ++k) {
                const auto chance = [&](const unsigned number) { return hash01(bath.seed + 60 + k, k, number); };
                const float since = bath.age - 0.85f - 0.75f * chance(1423);
                const float shine = Wave(since, 0.0f, 0.10f, 0.14f, 0.36f);
                if (shine <= 0.0f) {
                    continue;
                }
                const Vector3 toEye = Vector3Normalize(Vector3Subtract(view.camera.position, heart));
                const Vector3 place = Vector3Add(Vector3Add(heart, Vector3Scale(toEye, bath.radius)),
                                                 Vector3Add(Vector3Scale(right, (chance(1427) - 0.5f) * bath.height * 0.9f),
                                                            Vector3Scale(up, (chance(1429) - 0.5f) * bath.height * 0.9f)));
                for (const Vector3 way: {right, up}) {
                    const Vector3 arm = Vector3Scale(way, bath.height * 0.13f * shine);
                    DrawBand(view, std::array{Vector3Subtract(place, arm), place, Vector3Add(place, arm)},
                             std::array{0.0f, bath.height * 0.035f * shine, 0.0f}, Foam);
                }
            }
        }

        // A straight line of light that lies on the ground.
        void drawGroundLine(const FrameView &view, const Vector3 from, const Vector3 to, const float width, const Color color) {
            const Vector3 side = Vector3Scale(Vector3Normalize({to.z - from.z, 0.0f, from.x - to.x}), width * 0.5f);
            constexpr int steps = 6;
            const auto corner = [&](const int step, const float way) {
                Vector3 point = Vector3Add(Vector3Lerp(from, to, static_cast<float>(step) / steps), Vector3Scale(side, way));
                point.y = view.terrain.heightAt(point.x, point.z) + 0.027f;
                rlTexCoord2f(0.5f, 0.5f + 0.5f * way);
                rlVertex3f(point.x, point.y, point.z);
            };
            rlSetTexture(view.assets.glow().id);
            rlBegin(RL_QUADS);
            rlColor4ub(color.r, color.g, color.b, color.a);
            for (int k = 0; k < steps; ++k) {
                corner(k, -1.0f);
                corner(k + 1, -1.0f);
                corner(k + 1, 1.0f);
                corner(k, 1.0f);
            }
            rlEnd();
            rlSetTexture(0);
        }

        // The circle where a monster calls another one: two rings, a star that turns, and signs around it.
        void drawCircle(const FrameView &view, const Vector3 feet, const float radius, const float turn, const float shine, const Color color) {
            if (shine <= 0.0f) {
                return;
            }
            const Color bright = Fade(color, shine);
            const Color white = Fade(ColorBrightness(color, 0.75f), shine);
            for (const float ring: {1.0f, 0.74f}) {
                DrawGroundRing(view, feet, radius * ring, 0.050f, bright);
                DrawGroundRing(view, feet, radius * ring, 0.016f, white);
            }
            const auto at = [&](const float angle, const float far) { return Vector3Add(feet, Around(angle, radius * far, 0.0f)); };
            constexpr int tips = 5;
            for (int k = 0; k < tips; ++k) {
                const float angle = turn + static_cast<float>(k) * 2.0f * PI / tips;
                const float other = angle + 4.0f * PI / tips;
                drawGroundLine(view, at(angle, 0.74f), at(other, 0.74f), 0.040f, bright);
                drawGroundLine(view, at(angle, 0.74f), at(other, 0.74f), 0.013f, white);
            }
            // Each sign is made of three short strokes, never the same.
            constexpr int signs = 12;
            for (int k = 0; k < signs; ++k) {
                const float angle = -0.6f * turn + static_cast<float>(k) * 2.0f * PI / signs;
                for (int stroke = 0; stroke < 3; ++stroke) {
                    const auto corner = [&](const unsigned number) {
                        return at(angle + (hash01(k, stroke, number) - 0.5f) * 0.26f, 0.80f + 0.14f * hash01(k, stroke, number + 1));
                    };
                    drawGroundLine(view, corner(1433), corner(1439), 0.018f, white);
                }
            }
        }

        // The light that flies to the place of the new monster.
        void drawComet(const FrameView &view, const Vector3 from, const Vector3 to, const float flight, const Color color, const bool light) {
            constexpr int steps = 26;
            const float high = 0.45f + 0.16f * Vector3Distance(from, to);
            const auto at = [&](const float part) {
                Vector3 point = Vector3Lerp(from, to, part);
                point.y += high * 4.0f * part * (1.0f - part);
                return point;
            };
            const float head = std::min(flight, 1.0f), tail = std::max(0.0f, flight - 0.42f);
            if (tail >= 1.0f || flight <= 0.0f) {
                return;
            }
            std::vector<Vector3> points;
            std::vector<float> widths;
            for (int k = 0; k <= steps; ++k) {
                const float part = static_cast<float>(k) / steps;
                points.push_back(at(tail + (head - tail) * part));
                widths.push_back(0.085f * part * std::sqrt(part));
            }
            DrawBand(view, points, widths, light ? color : Fade(ColorBrightness(color, -0.35f), 0.75f));
            if (!light) {
                return;
            }
            std::ranges::for_each(widths, [](float &width) { width *= 0.40f; });
            DrawBand(view, points, widths, ColorBrightness(color, 0.8f));
            if (flight < 1.0f) {
                DrawGlow(view, points.back(), 0.26f, color, 0.9f);
                DrawGlow(view, points.back(), 0.09f, WHITE, 1.0f);
            }
            // Sparks fall from its trail.
            for (int k = 0; k < 40; ++k) {
                const float leave = hash01(k, 3, 1447);
                const float life = (flight - leave) / 0.7f;
                if (life > 0.0f && life < 1.0f) {
                    Vector3 point = Vector3Add(at(leave), Around(hash01(k, 5, 1451) * 2.0f * PI, 0.10f * life, 0.0f));
                    point.y -= 0.22f * life * life;
                    DrawGlow(view, point, 0.026f, color, 1.4f * (1.0f - life));
                }
            }
        }

        void drawCall(const FrameView &view, const scene::Call &call, const bool light) {
            const auto &caller = view.scene.motions().at(call.callerId);
            const auto &born = view.scene.motions().at(call.bornId);
            const auto onGround = [&](const Vector3 place) { return Vector3{place.x, view.terrain.heightAt(place.x, place.z), place.z}; };
            const Vector3 feet = onGround(caller.current), end = onGround(born.current);
            const float height = caller.body->height * caller.growth;
            const Color team = TeamColor(call.teamId);
            const Color color = light ? ColorBrightness(team, 0.15f) : ColorBrightness(team, -0.25f);
            const float shine = light ? 1.0f : 0.65f;

            const float open = Ramp(call.age, 0.0f, 0.30f);
            drawCircle(view, feet, (0.20f + height * 0.32f) * (0.5f + 0.5f * open), call.age * 1.5f,
                       shine * open * (1.0f - Ramp(call.age, 0.95f, 1.6f)), color);
            const Vector3 top = Vector3Add(feet, {0.0f, height * 1.25f, 0.0f});
            if (light) {
                // The light gathers above the head.
                const float ready = Wave(call.age, 0.05f, scene::Call::Leave - 0.02f, scene::Call::Leave, scene::Call::Leave + 0.10f);
                DrawGlow(view, top, 0.30f * ready, color, ready);
                DrawGlow(view, top, 0.10f * ready, WHITE, ready);
                for (int k = 0; k < 18; ++k) {
                    const float life = (call.age - 0.25f * hash01(k, 9, 1453)) / 0.32f;
                    if (life > 0.0f && life < 1.0f) {
                        const float angle = static_cast<float>(k) * 2.4f + 3.0f * life;
                        const Vector3 start = Vector3Add(feet, Around(angle, 0.20f + height * 0.3f, 0.02f));
                        DrawGlow(view, Vector3Lerp(start, top, life * life), 0.030f, color, 1.5f * life);
                    }
                }
            }
            drawComet(view, top, Vector3Add(end, {0.0f, 0.03f, 0.0f}),
                      (call.age - scene::Call::Leave) / (scene::Call::Land - scene::Call::Leave), color, light);
            const float landed = (call.age - scene::Call::Land) / 0.55f;
            if (landed > 0.0f && landed < 1.0f) {
                DrawGroundRing(view, end, 0.08f + 0.42f * std::sqrt(landed), 0.055f, Fade(color, shine * (1.0f - landed)));
            }
            drawCircle(view, end, 0.26f, -call.age * 1.5f, shine * Wave(call.age, scene::Call::Land, scene::Call::Land + 0.12f, 1.75f, 2.2f), color);
        }
    }

    void DrawCombatEffects(const FrameView &view, const float night) {
        const std::vector<Impact> impacts = findImpacts(view);
        const std::vector<Bath> baths = findBaths(view);
        const auto &calls = view.scene.calls();
        if (impacts.empty() && baths.empty() && calls.empty()) {
            return;
        }
        // Everything that shines is drawn twice: a deep color that shows by day, then the light itself.
        const auto drawShining = [&](const bool light) {
            const Lightning lightning(view, light);
            for (const Impact &impact: impacts) {
                drawShock(view, impact, light);
                if (impact.weapon == Weapon::Claws) {
                    drawSlashes(view, impact, light);
                } else {
                    drawFlash(view, impact, light);
                }
                if (impact.weapon == Weapon::Glow) {
                    drawBloom(view, impact, light);
                }
                if (impact.weapon == Weapon::Lightning) {
                    drawLeftArcs(lightning, impact);
                }
            }
            for (const Bath &bath: baths) {
                drawRibbons(view, bath, light);
            }
            for (const scene::Call &call: calls) {
                drawCall(view, call, light);
            }
        };

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const Impact &impact: impacts) {
            drawDust(view, impact, night);
            if (impact.weapon == Weapon::Iron) {
                drawDentSteam(view, impact, night);
            }
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const Impact &impact: impacts) {
            drawClods(view, impact, night);
            if (impact.weapon == Weapon::Claws) {
                drawSplinters(view, impact);
            }
        }
        drawShining(false);
        EndBlendMode();

        view.terrain.beginFlames(view.elapsed);
        for (const Impact &impact: impacts) {
            if (impact.weapon == Weapon::Fire) {
                drawLickingFlames(view, impact);
            }
        }
        view.terrain.endFlames();

        const AdditiveScope additive;
        drawShining(true);
        for (const Impact &impact: impacts) {
            if (impact.weapon == Weapon::Glow) {
                drawPollen(view, impact);
            }
        }
        for (const Bath &bath: baths) {
            drawBath(view, bath, night);
        }
    }

    std::generator<PointLight> CombatLights(const FrameView &view, const float night) {
        const float power = 0.45f + 0.75f * night;
        for (const scene::Blow &blow: view.scene.blows()) {
            const float strength = 2.4f * Wave(blow.age, -0.01f, 0.01f, 0.05f, 0.30f);
            if (strength > 0.01f) {
                const Vector3 feet{blow.place.x, view.terrain.heightAt(blow.place.x, blow.place.z), blow.place.z};
                co_yield PointLight{
                    .position = Vector3Subtract(Vector3Add(feet, {0.0f, blow.height * 0.6f, 0.0f}), Vector3Scale(blow.direction, 0.25f)),
                    .color = ColorVector(lookOf(blow.weapon).color, strength * power),
                    .radius = 1.5f + 0.2f * static_cast<float>(blow.level),
                    .priority = true
                };
            }
        }
        for (const Bath &bath: findBaths(view)) {
            co_yield PointLight{
                .position = Vector3Add(bath.feet, {0.0f, bath.height * 0.6f, 0.0f}),
                .color = ColorVector(Water, 1.5f * power * Wave(bath.age, 0.0f, 0.5f, 1.2f, 1.95f)),
                .radius = 1.7f,
                .priority = true
            };
        }
        for (const scene::Call &call: view.scene.calls()) {
            const Vector3 place = view.scene.motions().at(call.callerId).current;
            co_yield PointLight{
                .position = {place.x, view.terrain.heightAt(place.x, place.z) + 0.35f, place.z},
                .color = ColorVector(TeamColor(call.teamId), 1.6f * power * Wave(call.age, 0.0f, 0.35f, 0.8f, 1.6f)),
                .radius = 1.8f,
                .priority = true
            };
        }
    }
}
