#include "zioop/gui/render/effects/life_effects.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/lightning.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"

import std;


namespace gui::render {
    namespace {
        enum class Element { Fire, Storm, Light };

        // One monster that appears or vanishes. Ages are in seconds.
        struct Passage {
            Element element{Element::Light};
            bool birth{false};
            bool peaceful{false}; // It leaves without a fight.
            float age{};
            float presence{};     // How much of the body is there.
            int level{1};
            float height{};
            Vector3 feet{};
            Color color{};        // Main color of its sparks.
            int seed{};
            std::vector<Vector3> points{}; // Places on the body, where the sparks come from.
        };

        constexpr float BoltFall = 0.36f;  // The lightning strikes the ground, and the body forms in it.
        constexpr float LastSpark = 1.30f; // The storm goes back to the sky.

        float ramp(const float value, const float from, const float to) {
            const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        // Rises, then falls back to 0.
        float wave(const float value, const float start, const float full, const float fade, const float end) {
            return ramp(value, start, full) * (1.0f - ramp(value, fade, end));
        }

        Vector3 around(const float angle, const float radius, const float height) {
            return {std::cos(angle) * radius, height, std::sin(angle) * radius};
        }

        std::vector<Vector3> bodyPoints(const FrameView &view, const scene::AgentMotion &motion, const Passage &passage) {
            const auto &body = *motion.body;
            std::vector<Vector3> points;
            if (!body.detailed) {
                for (int k = 0; k < 16; ++k) {
                    const Vector3 offset = around(static_cast<float>(k) * 2.4f, 0.10f, passage.height * hash01(k, 0, 971));
                    points.push_back(Vector3Add(passage.feet, offset));
                }
                return points;
            }
            // The pose is shared by all the monsters of the same kind: it is set again for each of them.
            view.creatures.setPose(body, FrameView::agentPose(motion));
            const Vector3 place = Vector3Add(passage.feet, {0.0f, body.baseY * motion.growth, 0.0f});
            const Matrix world = MatrixMultiply(body.model.transform,
                                                PlacementTransform(place, motion.facing, body.scale * motion.growth));
            for (int bone = 0; bone < body.model.boneCount; ++bone) {
                const Vector3 rest = body.model.bindPose[bone].translation;
                points.push_back(Vector3Transform(Vector3Transform(rest, body.model.meshes[0].boneMatrices[bone]), world));
            }
            return points;
        }

        Passage describe(const scene::AgentMotion &motion, const std::size_t id, const std::size_t team, const Vector3 feet) {
            Passage passage{.height = motion.body->height * motion.growth, .feet = feet, .seed = static_cast<int>(id) * 101};
            if (const int fire = FireLevel(motion); fire > 0) {
                passage.element = Element::Fire;
                passage.level = fire;
                passage.color = {255, 150, 50, 255};
            } else if (const int storm = StormLevel(motion); storm > 0) {
                passage.element = Element::Storm;
                passage.level = storm;
                passage.color = {60, 240, 215, 255};
            } else {
                passage.level = std::clamp(static_cast<int>(motion.level), 1, 4);
                passage.color = ColorBrightness(TeamColor(team), 0.25f);
            }
            return passage;
        }

        std::vector<Passage> findPassages(const FrameView &view) {
            std::vector<Passage> passages;
            for (const auto &[id, agent]: view.snapshot.agents) {
                const auto it = view.scene.motions().find(id);
                if (it == view.scene.motions().end() || it->second.age >= scene::BirthDuration) {
                    continue;
                }
                Passage passage = describe(it->second, id, agent.teamId, view.agentFeet(id, agent));
                passage.birth = true;
                passage.age = it->second.age;
                passage.presence = scene::Presence(it->second);
                passage.points = bodyPoints(view, it->second, passage);
                passages.push_back(std::move(passage));
            }
            for (const auto &corpse: view.scene.corpses()) {
                if (corpse.age < 0.0f || corpse.age >= scene::DeathDuration) {
                    continue;
                }
                Passage passage = describe(corpse.motion, corpse.id, corpse.teamId, view.corpseFeet(corpse));
                passage.peaceful = corpse.peaceful;
                passage.age = corpse.age;
                passage.presence = scene::Presence(corpse);
                passage.points = bodyPoints(view, corpse.motion, passage);
                passages.push_back(std::move(passage));
            }
            return passages;
        }

        // A particle only depends on the time since it left: its life goes from 0 to 1, outside of it is not there.
        struct Particle {
            Vector3 origin{};
            float life{-1.0f};
            float random{};
            float turn{};

            [[nodiscard]] bool alive() const { return life > 0.0f && life < 1.0f; }

            // It shows quickly, then fades slowly.
            [[nodiscard]] float fade() const { return std::min(life * 7.0f, 1.0f) * (1.0f - life); }
        };

        // Number k of the particles that leave the body one after the other.
        Particle fromBody(const Passage &passage, const int k, const float start, const float end, const float duration) {
            const auto chance = [&](const unsigned number) { return hash01(passage.seed + k, k, number); };
            const float leave = start + (end - start) * chance(977);
            const auto point = static_cast<std::size_t>(chance(983) * static_cast<float>(passage.points.size()));
            return {
                .origin = passage.points[std::min(point, passage.points.size() - 1)],
                .life = (passage.age - leave) / (duration * (0.7f + 0.3f * chance(991))),
                .random = chance(997),
                .turn = chance(1009) * 2.0f * PI
            };
        }

        void drawGlow(const FrameView &view, const Vector3 position, const float size, const Color color, const float strength) {
            DrawBillboard(view.camera, view.assets.glow(), position, size, Fade(color, std::clamp(strength, 0.0f, 1.0f)));
        }

        // A light column, soft on its sides and at its top.
        void drawBeam(const FrameView &view, const Vector3 foot, const float height, const float width, const Color color,
                      const float strength) {
            const Vector3 toEye = Vector3Subtract(view.camera.position, foot);
            const Vector3 side = Vector3Scale(Vector3Normalize({toEye.z, 0.0f, -toEye.x}), width * 0.5f);
            const Vector3 top = Vector3Add(foot, {0.0f, height, 0.0f});
            const Color bright = Fade(color, std::clamp(strength, 0.0f, 1.0f));
            const auto corner = [](const Vector3 point, const float v, const Color shade) {
                rlColor4ub(shade.r, shade.g, shade.b, shade.a);
                rlTexCoord2f(0.5f, v);
                rlVertex3f(point.x, point.y, point.z);
            };
            rlSetTexture(view.assets.glow().id);
            rlBegin(RL_QUADS);
            corner(Vector3Subtract(foot, side), 0.0f, bright);
            corner(Vector3Add(foot, side), 1.0f, bright);
            corner(Vector3Add(top, side), 1.0f, Fade(color, 0.0f));
            corner(Vector3Subtract(top, side), 0.0f, Fade(color, 0.0f));
            rlEnd();
            rlSetTexture(0);
        }

        // Burnt skin: a thin flake that tumbles in the air.
        void drawFlake(const Vector3 middle, const float size, const float spin, const Color color) {
            const Vector3 across = Vector3Scale({std::cos(spin), std::sin(spin * 1.7f) * 0.6f, std::sin(spin)}, size);
            const Vector3 along = Vector3Scale({-std::sin(spin * 0.6f), std::cos(spin * 1.3f), 0.5f * std::cos(spin)}, size * 0.7f);
            const auto corner = [&](const Vector3 offset) {
                rlVertex3f(middle.x + offset.x, middle.y + offset.y, middle.z + offset.z);
            };
            rlBegin(RL_QUADS);
            rlColor4ub(color.r, color.g, color.b, color.a);
            // Both sides: a flake shows its back half of the time.
            corner(across);
            corner(along);
            corner(Vector3Negate(across));
            corner(Vector3Negate(along));
            corner(Vector3Negate(along));
            corner(Vector3Negate(across));
            corner(along);
            corner(across);
            rlEnd();
        }

        // Smoke and ashes above the burning body.
        void drawSmoke(const FrameView &view, const Passage &passage) {
            if (passage.birth || passage.peaceful || passage.element != Element::Fire) {
                return;
            }
            for (int k = 0; k < 6 + 5 * passage.level; ++k) {
                const Particle smoke = fromBody(passage, k + 700, 0.1f, 1.1f, 0.9f);
                if (smoke.alive()) {
                    Vector3 position = smoke.origin;
                    position.x += 0.10f * smoke.life;
                    position.y += passage.height * 1.1f * smoke.life;
                    drawGlow(view, position, passage.height * (0.25f + 0.60f * smoke.life), {70, 64, 62, 255}, 0.28f * smoke.fade());
                }
            }
            for (int k = 0; k < 24 + 18 * passage.level; ++k) {
                const Particle ash = fromBody(passage, k, 0.0f, 1.1f, 0.9f);
                if (ash.alive()) {
                    const float swing = ash.turn + ash.life * 5.0f;
                    Vector3 position = Vector3Add(ash.origin, around(swing, 0.07f * ash.life, passage.height * (0.35f + 0.9f * ash.random) * ash.life));
                    position.x += 0.16f * ash.life * ash.life;
                    const auto shade = static_cast<unsigned char>(28.0f + 50.0f * ash.random);
                    drawFlake(position, passage.height * (0.014f + 0.016f * ash.random), swing * 2.0f,
                              Fade(Color{shade, shade, shade, 255}, std::min(ash.fade() * 2.2f, 1.0f)));
                }
            }
        }

        void drawFlames(const FrameView &view, const Passage &passage) {
            const float height = passage.height;
            if (!passage.birth) {
                // Small flames where the skin burns.
                const float strength = wave(passage.age, 0.0f, 0.25f, 0.75f, 1.35f);
                const int count = std::min(4 + 3 * passage.level, static_cast<int>(passage.points.size()));
                for (int k = 0; strength > 0.0f && k < count; ++k) {
                    const auto point = static_cast<std::size_t>(k) * passage.points.size() / static_cast<std::size_t>(count);
                    const float length = height * (0.28f + 0.22f * hash01(passage.seed, k, 1019)) * (0.5f + 0.5f * strength);
                    const Vector3 foot = Vector3Subtract(passage.points[point], {0.0f, length * 0.25f, 0.0f});
                    DrawFlame(view, view.terrain.torchFire(), foot, {0.0f, length, 0.0f}, length * 0.8f, passage.seed + k, strength);
                }
                return;
            }
            // A circle of fire opens on the ground, one flame after the other, then closes on the body.
            const int ring = 6 + 3 * passage.level;
            const float opened = 0.17f + 0.055f * static_cast<float>(passage.level);
            const float radius = opened * (1.0f - 0.45f * ramp(passage.age, 0.35f, 0.85f));
            for (int k = 0; k < ring; ++k) {
                const float share = static_cast<float>(k) / static_cast<float>(ring);
                const float strength = wave(passage.age, 0.30f * share, 0.30f * share + 0.14f, 0.80f, 1.25f);
                const float angle = share * 2.0f * PI + passage.age * 1.6f;
                const float length = height * (0.34f + 0.14f * hash01(passage.seed, k, 1021)) * (0.4f + 0.6f * strength);
                DrawFlame(view, view.terrain.torchFire(), Vector3Add(passage.feet, around(angle, radius, -0.02f)),
                          {0.0f, length, 0.0f}, length * 0.85f, passage.seed + k, strength);
            }
            // The column climbs with the body that it creates.
            const float column = wave(passage.age, 0.28f, 0.50f, 0.95f, 1.40f);
            const int flames = 3 + passage.level;
            for (int k = 0; column > 0.0f && k < flames; ++k) {
                const float angle = static_cast<float>(k) * 2.4f + passage.age * 3.0f;
                const float up = height * (0.75f * passage.presence - 0.05f + 0.16f * hash01(passage.seed, k, 1031));
                const float length = height * (0.75f + 0.35f * hash01(passage.seed, k, 1033));
                DrawFlame(view, view.terrain.campFire(), Vector3Add(passage.feet, around(angle, radius * 0.45f, up)),
                          {0.0f, length, 0.0f}, length * 0.62f, passage.seed + 40 + k, 0.85f * column);
            }
        }

        // Drawn twice: first a deep orange that shows in front of a bright sky, then the light itself.
        void drawEmber(const FrameView &view, const Vector3 position, const float size, const Color color, const float strength,
                       const bool light) {
            drawGlow(view, position, size, light ? color : Color{235, 85, 10, 255}, light ? strength : 0.6f * strength);
        }

        void drawFireSparks(const FrameView &view, const Passage &passage, const float night, const bool light) {
            const float height = passage.height;
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.4f, 0.0f});
            const float haze = light ? 0.16f + 0.26f * night : 0.0f;
            if (passage.birth) {
                drawGlow(view, heart, height * 2.6f, {255, 105, 30, 255}, haze * wave(passage.age, 0.05f, 0.5f, 1.0f, 1.6f));
                for (int k = 0; k < 16 + 16 * passage.level; ++k) {
                    const Particle ember = fromBody(passage, k, 0.10f, 1.05f, 0.75f);
                    if (ember.alive()) {
                        const float radius = (0.14f + 0.06f * static_cast<float>(passage.level)) * (1.1f - 0.5f * ember.life);
                        const Vector3 position = Vector3Add(passage.feet, around(ember.turn + ember.life * 5.0f, radius,
                                                                                height * (0.6f + 1.1f * ember.random) * ember.life));
                        drawEmber(view, position, 0.030f * (1.2f - 0.6f * ember.life), passage.color, 1.6f * ember.fade(), light);
                    }
                }
                return;
            }
            drawGlow(view, heart, height * 2.2f, {255, 95, 25, 255}, haze * wave(passage.age, 0.0f, 0.4f, 0.9f, 1.7f));
            for (int k = 0; k < 30 + 30 * passage.level; ++k) {
                const Particle ember = fromBody(passage, k + 300, 0.0f, 1.2f, 0.85f);
                if (ember.alive()) {
                    Vector3 position = Vector3Add(ember.origin, around(ember.turn + ember.life * 6.0f, 0.06f * ember.life,
                                                                       height * (0.6f + 1.2f * ember.random) * ember.life));
                    position.x += 0.12f * ember.life * ember.life;
                    drawEmber(view, position, 0.026f * (1.3f - 0.8f * ember.life), passage.color, 1.7f * ember.fade(), light);
                }
            }
        }

        // Arcs that jump from one place of the body to another.
        void drawBodyArcs(const Lightning &lightning, const Passage &passage, const int count, const float strength) {
            const int beat = static_cast<int>(passage.age * 14.0f);
            for (int k = 0; strength > 0.0f && k < count; ++k) {
                const auto pick = [&](const unsigned number) {
                    const float chance = hash01(passage.seed + beat * 13, k, number);
                    return passage.points[static_cast<std::size_t>(chance * 0.999f * static_cast<float>(passage.points.size()))];
                };
                lightning.arc(pick(1039), pick(1049), passage.height * 0.040f, 0.45f, passage.seed + 37 * k, strength);
            }
        }

        // One bolt between the ground and the sky. Its way stays the same, only its small breaks move.
        void drawSkyBolt(const Lightning &lightning, const Passage &passage, const Vector3 foot, const float width,
                         const float strength) {
            constexpr int parts = 6;
            constexpr float reach = 5.5f;
            Vector3 last = foot;
            for (int k = 1; k <= parts; ++k) {
                const auto jitter = [&](const unsigned number) { return hash01(passage.seed, k, number) - 0.5f; };
                const float up = reach * static_cast<float>(k) / static_cast<float>(parts);
                const Vector3 next = Vector3Add(foot, {jitter(1051) * 0.9f, up, jitter(1061) * 0.9f});
                // The bolt gets lost in the sky.
                const float left = strength * (1.0f - 0.75f * static_cast<float>(k) / static_cast<float>(parts));
                lightning.arc(last, next, width, 0.20f, passage.seed + 71 * k, left);
                lightning.arc(last, next, width * 0.5f, 0.38f, passage.seed + 83 * k, 0.6f * left);
                if (k <= passage.level + 1) {
                    const Vector3 side{jitter(1063) * 1.7f, -0.35f * reach / parts, jitter(1069) * 1.7f};
                    lightning.arc(next, Vector3Add(next, side), width * 0.45f, 0.35f, passage.seed + 97 * k, 0.6f * left);
                }
                last = next;
            }
        }

        void drawStormBirth(const Lightning &lightning, const Passage &passage, const float night) {
            const auto level = static_cast<float>(passage.level);
            const float reach = 0.20f + 0.07f * level;
            const Vector3 ground = Vector3Add(passage.feet, {0.0f, 0.03f, 0.0f});

            // The ground crackles before the strike.
            const float crackle = wave(passage.age, 0.0f, 0.15f, BoltFall + 0.10f, BoltFall + 0.35f);
            for (int k = 0; k < 3 + 2 * passage.level; ++k) {
                const float angle = static_cast<float>(k) * 2.4f + std::floor(passage.age * 9.0f) * 0.7f;
                const Vector3 end = Vector3Add(ground, around(angle, reach * (0.4f + 0.6f * crackle), 0.02f));
                lightning.arc(ground, end, 0.012f + 0.003f * level, 0.40f, passage.seed + 43 * k, 0.9f * crackle);
            }

            // It strikes three times: bright, then weaker, then bright again.
            const float since = passage.age - BoltFall;
            const float strike = ramp(since, 0.0f, 0.02f) * (1.0f - ramp(since, 0.26f, 0.38f));
            const float flash = strike * (0.72f + 0.28f * std::cos(since * 2.0f * PI / 0.12f));
            if (strike > 0.0f) {
                drawSkyBolt(lightning, passage, ground, 0.016f + 0.015f * level, flash);
                const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.45f, 0.0f});
                lightning.glow(heart, 0.7f + 0.35f * level, Lightning::Cold, (0.45f + 0.3f * night) * flash);
                lightning.glow(ground, 0.25f + 0.12f * level, Lightning::Core, flash);
            }
            // The shock runs away on the ground.
            const float wide = since / 0.42f;
            if (wide > 0.0f && wide < 1.0f) {
                constexpr int sides = 12;
                const float radius = (0.30f + 0.16f * level) * std::sqrt(wide);
                for (int k = 0; k < sides; ++k) {
                    const auto corner = [&](const int number) {
                        return Vector3Add(ground, around(static_cast<float>(number) * 2.0f * PI / sides, radius, 0.0f));
                    };
                    lightning.arc(corner(k), corner(k + 1), 0.022f, 0.16f, passage.seed + 59 * k, 0.8f * (1.0f - wide));
                }
            }
            drawBodyArcs(lightning, passage, 2 + 2 * passage.level, 0.9f * wave(passage.age, 0.45f, 0.6f, 1.15f, 1.65f));
            // Sparks fly to the body from all around.
            for (int k = 0; k < 12 + 12 * passage.level; ++k) {
                const Particle spark = fromBody(passage, k, BoltFall, 1.0f, 0.5f);
                if (spark.alive()) {
                    const float far = reach * 1.8f * (1.0f - spark.life) * (1.0f - spark.life);
                    const Vector3 position = Vector3Add(spark.origin, around(spark.turn + spark.life * 2.0f, far, far * (0.6f - spark.random)));
                    lightning.glow(position, 0.030f, passage.color, 1.8f * std::min(spark.life * 5.0f, 1.0f) * (1.0f - spark.life * 0.6f));
                }
            }
        }

        void drawStormDeath(const Lightning &lightning, const Passage &passage, const float night) {
            const auto level = static_cast<float>(passage.level);
            drawBodyArcs(lightning, passage, 1 + 2 * passage.level, 0.9f * wave(passage.age, 0.0f, 0.1f, 0.6f, 1.2f));
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.3f, 0.0f});
            lightning.glow(heart, passage.height * 2.4f, {35, 200, 210, 255},
                           (0.18f + 0.26f * night) * wave(passage.age, 0.0f, 0.4f, 0.9f, 1.6f));
            for (int k = 0; k < 20 + 22 * passage.level; ++k) {
                const Particle spark = fromBody(passage, k, 0.0f, 1.1f, 0.85f);
                if (spark.alive()) {
                    // The sky sucks them up: slow at first, then faster and faster.
                    const float up = spark.life * spark.life * (1.0f + 0.35f * level) * (0.7f + 0.6f * spark.random);
                    const Vector3 position = Vector3Add(spark.origin, around(spark.turn + 5.0f * spark.life, 0.10f * spark.life * (1.0f - spark.life), up));
                    lightning.glow(position, 0.028f, passage.color, 1.9f * spark.fade());
                }
            }
            const float since = passage.age - LastSpark;
            const float strike = ramp(since, 0.0f, 0.03f) * (1.0f - ramp(since, 0.14f, 0.32f));
            if (strike > 0.0f) {
                const Vector3 foot = Vector3Add(passage.feet, {0.0f, 0.05f, 0.0f});
                drawSkyBolt(lightning, passage, foot, 0.008f + 0.009f * level, strike);
                lightning.glow(foot, 0.35f + 0.20f * level, Lightning::Cold, (0.5f + 0.3f * night) * strike);
            }
        }

        // The usual aliens come and go in a beam with the color of their team.
        void drawLight(const FrameView &view, const Passage &passage, const float night) {
            const float beam = passage.birth ? wave(passage.age, 0.0f, 0.35f, 0.8f, 1.5f)
                                             : wave(passage.age, 0.0f, 0.4f, 1.0f, 1.8f);
            const float shine = 0.45f + 0.25f * night;
            const float tall = 0.9f + 0.35f * static_cast<float>(passage.level);
            drawBeam(view, passage.feet, tall, 0.42f * (0.4f + 0.6f * beam), passage.color, shine * beam);
            drawBeam(view, passage.feet, tall * 0.8f, 0.14f, ColorBrightness(passage.color, 0.6f), 1.2f * shine * beam);
            drawGlow(view, Vector3Add(passage.feet, {0.0f, 0.05f, 0.0f}), 0.7f, passage.color, shine * beam);
            for (int k = 0; k < 10 + 8 * passage.level; ++k) {
                const Particle mote = fromBody(passage, k, 0.0f, 1.0f, 0.75f);
                if (mote.alive()) {
                    const Vector3 position = Vector3Add(passage.feet, around(mote.turn + 3.0f * mote.life, 0.08f + 0.10f * mote.random, tall * mote.life));
                    drawGlow(view, position, 0.032f, passage.color, 1.8f * mote.fade());
                }
            }
        }

        // Without a fight, the body turns into a few slow motes.
        void drawPeace(const FrameView &view, const Passage &passage, const float night) {
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.5f, 0.0f});
            drawGlow(view, heart, passage.height * 2.0f, passage.color, (0.12f + 0.20f * night) * wave(passage.age, 0.0f, 0.6f, 1.1f, 2.0f));
            for (int k = 0; k < 14 + 10 * passage.level; ++k) {
                const Particle mote = fromBody(passage, k, 0.15f, 1.3f, 0.95f);
                if (mote.alive()) {
                    const Vector3 position = Vector3Add(mote.origin, around(mote.turn + 2.0f * mote.life, 0.08f * mote.life,
                                                                            passage.height * (0.4f + 0.5f * mote.random) * mote.life));
                    drawGlow(view, position, 0.026f, passage.color, 1.5f * mote.fade());
                }
            }
        }
    }

    void DrawLifeEffects(const FrameView &view, const float night) {
        const std::vector<Passage> passages = findPassages(view);
        if (passages.empty()) {
            return;
        }
        const auto drawStorms = [&](const Lightning &lightning) {
            for (const auto &passage: passages) {
                if (passage.element == Element::Storm && !passage.peaceful) {
                    passage.birth ? drawStormBirth(lightning, passage, night) : drawStormDeath(lightning, passage, night);
                }
            }
        };

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &passage: passages) {
            drawSmoke(view, passage);
            if (passage.element == Element::Fire && !passage.peaceful) {
                drawFireSparks(view, passage, night, false);
            }
        }
        drawStorms({view, false});
        EndBlendMode();

        view.terrain.beginFlames(view.elapsed);
        for (const auto &passage: passages) {
            if (passage.element == Element::Fire && !passage.peaceful) {
                drawFlames(view, passage);
            }
        }
        view.terrain.endFlames();

        const AdditiveScope additive;
        for (const auto &passage: passages) {
            if (passage.peaceful) {
                drawPeace(view, passage, night);
            } else if (passage.element == Element::Fire) {
                drawFireSparks(view, passage, night, true);
            } else if (passage.element == Element::Light) {
                drawLight(view, passage, night);
            }
        }
        drawStorms({view, true});
    }

    std::generator<PointLight> LifeLights(const FrameView &view, const float night) {
        for (const auto &passage: findPassages(view)) {
            const float age = passage.age;
            const auto level = static_cast<float>(passage.level);
            const float flicker = 0.88f + 0.12f * std::sin(age * 43.0f) * std::sin(age * 17.0f);
            float strength = 0.0f;
            Vector3 color = ColorVector(passage.color, 1.0f);
            if (passage.peaceful) {
                strength = 0.7f * wave(age, 0.0f, 0.6f, 1.1f, 2.0f);
            } else if (passage.element == Element::Fire) {
                color = {1.0f, 0.46f, 0.15f};
                strength = passage.birth ? wave(age, 0.0f, 0.5f, 1.0f, 1.65f) : wave(age, 0.0f, 0.4f, 0.9f, 1.7f);
                strength *= (1.2f + 0.6f * level) * flicker;
            } else if (passage.element == Element::Storm) {
                color = {0.35f, 0.85f, 1.0f};
                const float strike = passage.birth ? wave(age, BoltFall, BoltFall + 0.02f, BoltFall + 0.2f, BoltFall + 0.5f)
                                                   : 0.7f * wave(age, LastSpark, LastSpark + 0.03f, LastSpark + 0.12f, LastSpark + 0.35f);
                const float glow = passage.birth ? wave(age, 0.0f, 0.2f, 1.1f, 1.65f) : wave(age, 0.0f, 0.4f, 0.9f, 1.6f);
                strength = (1.6f + 1.1f * level) * strike * flicker + (0.4f + 0.3f * level) * glow * flicker;
            } else {
                strength = 1.3f * (passage.birth ? wave(age, 0.0f, 0.4f, 0.8f, 1.5f) : wave(age, 0.0f, 0.4f, 1.0f, 1.8f));
            }
            if (strength > 0.01f) {
                co_yield PointLight{
                    .position = Vector3Add(passage.feet, {0.0f, 0.15f + passage.height * 0.5f, 0.0f}),
                    .color = Vector3Scale(color, strength * (0.45f + 0.75f * night)),
                    .radius = 1.6f + 0.5f * level,
                    .priority = true
                };
            }
        }
    }

    std::vector<GroundMark> GroundMarks(const FrameView &view) {
        std::vector<GroundMark> marks;
        for (const auto &corpse: view.scene.corpses()) {
            const int level = std::max(FireLevel(corpse.motion), StormLevel(corpse.motion));
            if (corpse.peaceful || level == 0 || corpse.age < 0.0f) {
                continue;
            }
            marks.push_back({
                .position = view.corpseFeet(corpse),
                .radius = 0.22f + 0.06f * static_cast<float>(level),
                .strength = wave(corpse.age, 0.0f, 1.0f, 4.2f, scene::MarkDuration),
                .heat = wave(corpse.age, 0.0f, 0.8f, 1.2f, 4.7f),
                .storm = StormLevel(corpse.motion) > 0
            });
        }
        return marks;
    }
}
