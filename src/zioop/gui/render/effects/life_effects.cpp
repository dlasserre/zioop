#include "zioop/gui/render/effects/life_effects.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/lantern_light.hpp"
#include "zioop/gui/render/effects/lightning.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"

import std;


namespace gui::render {
    namespace {
        enum class Element { Fire, Storm, Forge, Lantern, Light };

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

        std::vector<Vector3> bodyPoints(const FrameView &view, const scene::AgentMotion &motion, const Passage &passage) {
            const auto &body = *motion.body;
            if (!body.detailed) {
                std::vector<Vector3> points;
                for (int k = 0; k < 16; ++k) {
                    const Vector3 offset = Around(static_cast<float>(k) * 2.4f, 0.10f, passage.height * hash01(k, 0, 971));
                    points.push_back(Vector3Add(passage.feet, offset));
                }
                return points;
            }
            return BonePlaces(view, motion, passage.feet);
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
            } else if (const int forge = ForgeLevel(motion); forge > 0) {
                passage.element = Element::Forge;
                passage.level = forge;
                passage.color = {255, 165, 70, 255};
            } else if (const int lantern = LanternLevel(motion); lantern > 0) {
                passage.element = Element::Lantern;
                passage.level = lantern;
                passage.color = LanternGold;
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
                    DrawGlow(view, position, passage.height * (0.25f + 0.60f * smoke.life), {70, 64, 62, 255}, 0.28f * smoke.fade());
                }
            }
            for (int k = 0; k < 24 + 18 * passage.level; ++k) {
                const Particle ash = fromBody(passage, k, 0.0f, 1.1f, 0.9f);
                if (ash.alive()) {
                    const float swing = ash.turn + ash.life * 5.0f;
                    Vector3 position = Vector3Add(ash.origin, Around(swing, 0.07f * ash.life, passage.height * (0.35f + 0.9f * ash.random) * ash.life));
                    position.x += 0.16f * ash.life * ash.life;
                    const auto shade = static_cast<unsigned char>(28.0f + 50.0f * ash.random);
                    DrawFlake(position, passage.height * (0.014f + 0.016f * ash.random), swing * 2.0f,
                              Fade(Color{shade, shade, shade, 255}, std::min(ash.fade() * 2.2f, 1.0f)));
                }
            }
        }

        void drawFlames(const FrameView &view, const Passage &passage) {
            const float height = passage.height;
            if (!passage.birth) {
                // Small flames where the skin burns.
                const float strength = Wave(passage.age, 0.0f, 0.25f, 0.75f, 1.35f);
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
            const float radius = opened * (1.0f - 0.45f * Ramp(passage.age, 0.35f, 0.85f));
            for (int k = 0; k < ring; ++k) {
                const float share = static_cast<float>(k) / static_cast<float>(ring);
                const float strength = Wave(passage.age, 0.30f * share, 0.30f * share + 0.14f, 0.80f, 1.25f);
                const float angle = share * 2.0f * PI + passage.age * 1.6f;
                const float length = height * (0.34f + 0.14f * hash01(passage.seed, k, 1021)) * (0.4f + 0.6f * strength);
                DrawFlame(view, view.terrain.torchFire(), Vector3Add(passage.feet, Around(angle, radius, -0.02f)),
                          {0.0f, length, 0.0f}, length * 0.85f, passage.seed + k, strength);
            }
            // The column climbs with the body that it creates.
            const float column = Wave(passage.age, 0.28f, 0.50f, 0.95f, 1.40f);
            const int flames = 3 + passage.level;
            for (int k = 0; column > 0.0f && k < flames; ++k) {
                const float angle = static_cast<float>(k) * 2.4f + passage.age * 3.0f;
                const float up = height * (0.75f * passage.presence - 0.05f + 0.16f * hash01(passage.seed, k, 1031));
                const float length = height * (0.75f + 0.35f * hash01(passage.seed, k, 1033));
                DrawFlame(view, view.terrain.campFire(), Vector3Add(passage.feet, Around(angle, radius * 0.45f, up)),
                          {0.0f, length, 0.0f}, length * 0.62f, passage.seed + 40 + k, 0.85f * column);
            }
        }

        // Drawn twice: first a deep orange that shows in front of a bright sky, then the light itself.
        void drawEmber(const FrameView &view, const Vector3 position, const float size, const Color color, const float strength,
                       const bool light) {
            DrawGlow(view, position, size, light ? color : Color{235, 85, 10, 255}, light ? strength : 0.6f * strength);
        }

        void drawFireSparks(const FrameView &view, const Passage &passage, const float night, const bool light) {
            const float height = passage.height;
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.4f, 0.0f});
            const float haze = light ? 0.16f + 0.26f * night : 0.0f;
            if (passage.birth) {
                DrawGlow(view, heart, height * 2.6f, {255, 105, 30, 255}, haze * Wave(passage.age, 0.05f, 0.5f, 1.0f, 1.6f));
                for (int k = 0; k < 16 + 16 * passage.level; ++k) {
                    const Particle ember = fromBody(passage, k, 0.10f, 1.05f, 0.75f);
                    if (ember.alive()) {
                        const float radius = (0.14f + 0.06f * static_cast<float>(passage.level)) * (1.1f - 0.5f * ember.life);
                        const Vector3 position = Vector3Add(passage.feet, Around(ember.turn + ember.life * 5.0f, radius,
                                                                                height * (0.6f + 1.1f * ember.random) * ember.life));
                        drawEmber(view, position, 0.030f * (1.2f - 0.6f * ember.life), passage.color, 1.6f * ember.fade(), light);
                    }
                }
                return;
            }
            DrawGlow(view, heart, height * 2.2f, {255, 95, 25, 255}, haze * Wave(passage.age, 0.0f, 0.4f, 0.9f, 1.7f));
            for (int k = 0; k < 30 + 30 * passage.level; ++k) {
                const Particle ember = fromBody(passage, k + 300, 0.0f, 1.2f, 0.85f);
                if (ember.alive()) {
                    Vector3 position = Vector3Add(ember.origin, Around(ember.turn + ember.life * 6.0f, 0.06f * ember.life,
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
            const float crackle = Wave(passage.age, 0.0f, 0.15f, BoltFall + 0.10f, BoltFall + 0.35f);
            for (int k = 0; k < 3 + 2 * passage.level; ++k) {
                const float angle = static_cast<float>(k) * 2.4f + std::floor(passage.age * 9.0f) * 0.7f;
                const Vector3 end = Vector3Add(ground, Around(angle, reach * (0.4f + 0.6f * crackle), 0.02f));
                lightning.arc(ground, end, 0.012f + 0.003f * level, 0.40f, passage.seed + 43 * k, 0.9f * crackle);
            }

            // It strikes three times: bright, then weaker, then bright again.
            const float since = passage.age - BoltFall;
            const float strike = Ramp(since, 0.0f, 0.02f) * (1.0f - Ramp(since, 0.26f, 0.38f));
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
                        return Vector3Add(ground, Around(static_cast<float>(number) * 2.0f * PI / sides, radius, 0.0f));
                    };
                    lightning.arc(corner(k), corner(k + 1), 0.022f, 0.16f, passage.seed + 59 * k, 0.8f * (1.0f - wide));
                }
            }
            drawBodyArcs(lightning, passage, 2 + 2 * passage.level, 0.9f * Wave(passage.age, 0.45f, 0.6f, 1.15f, 1.65f));
            // Sparks fly to the body from all around.
            for (int k = 0; k < 12 + 12 * passage.level; ++k) {
                const Particle spark = fromBody(passage, k, BoltFall, 1.0f, 0.5f);
                if (spark.alive()) {
                    const float far = reach * 1.8f * (1.0f - spark.life) * (1.0f - spark.life);
                    const Vector3 position = Vector3Add(spark.origin, Around(spark.turn + spark.life * 2.0f, far, far * (0.6f - spark.random)));
                    lightning.glow(position, 0.030f, passage.color, 1.8f * std::min(spark.life * 5.0f, 1.0f) * (1.0f - spark.life * 0.6f));
                }
            }
        }

        void drawStormDeath(const Lightning &lightning, const Passage &passage, const float night) {
            const auto level = static_cast<float>(passage.level);
            drawBodyArcs(lightning, passage, 1 + 2 * passage.level, 0.9f * Wave(passage.age, 0.0f, 0.1f, 0.6f, 1.2f));
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.3f, 0.0f});
            lightning.glow(heart, passage.height * 2.4f, {35, 200, 210, 255},
                           (0.18f + 0.26f * night) * Wave(passage.age, 0.0f, 0.4f, 0.9f, 1.6f));
            for (int k = 0; k < 20 + 22 * passage.level; ++k) {
                const Particle spark = fromBody(passage, k, 0.0f, 1.1f, 0.85f);
                if (spark.alive()) {
                    // The sky sucks them up: slow at first, then faster and faster.
                    const float up = spark.life * spark.life * (1.0f + 0.35f * level) * (0.7f + 0.6f * spark.random);
                    const Vector3 position = Vector3Add(spark.origin, Around(spark.turn + 5.0f * spark.life, 0.10f * spark.life * (1.0f - spark.life), up));
                    lightning.glow(position, 0.028f, passage.color, 1.9f * spark.fade());
                }
            }
            const float since = passage.age - LastSpark;
            const float strike = Ramp(since, 0.0f, 0.03f) * (1.0f - Ramp(since, 0.14f, 0.32f));
            if (strike > 0.0f) {
                const Vector3 foot = Vector3Add(passage.feet, {0.0f, 0.05f, 0.0f});
                drawSkyBolt(lightning, passage, foot, 0.008f + 0.009f * level, strike);
                lightning.glow(foot, 0.35f + 0.20f * level, Lightning::Cold, (0.5f + 0.3f * night) * strike);
            }
        }

        // A golem is put together in a cloud of steam, and falls apart in another one.
        void drawForgeSteam(const FrameView &view, const Passage &passage, const float night) {
            const float height = passage.height;
            for (int k = 0; k < 10 + 7 * passage.level; ++k) {
                const Particle cloud = passage.birth ? fromBody(passage, k, 0.75f, 1.15f, 0.8f) : fromBody(passage, k, 0.0f, 0.9f, 0.9f);
                if (cloud.alive()) {
                    // The steam runs away on every side, then climbs.
                    const float far = height * (0.5f + 0.5f * cloud.random) * std::sqrt(cloud.life);
                    const Vector3 position = Vector3Add(cloud.origin, Around(cloud.turn, far, height * 0.7f * cloud.life * cloud.life));
                    DrawSteam(view, position, height * (0.22f + 0.60f * cloud.life), 0.40f * cloud.fade(), night);
                }
            }
        }

        // Sparks of a grinding wheel: they jump out of the body, fall, and die on the ground.
        void drawForgeSparks(const FrameView &view, const Passage &passage, const float night, const bool light) {
            const float height = passage.height;
            const float end = passage.birth ? 0.95f : 1.0f;
            for (int k = 0; k < 40 + 30 * passage.level; ++k) {
                const Particle spark = fromBody(passage, k + 200, 0.05f, end, 0.55f);
                if (spark.alive()) {
                    const float time = spark.life * 0.45f;
                    const float push = height * (0.9f + 1.6f * spark.random);
                    const Vector3 start = Around(spark.turn, push, height * (1.0f + 1.8f * spark.random));
                    const Vector3 speed{start.x, start.y - 5.2f * time, start.z};
                    Vector3 position = Vector3Add(spark.origin, Vector3Scale(start, time));
                    position.y = std::max(position.y - 2.6f * time * time, passage.feet.y + 0.01f);
                    DrawHotSpark(view, position, speed, 0.022f, 1.6f * (1.0f - spark.life), light);
                }
            }
            if (!light) {
                return;
            }
            // The light of the heart that starts, or that goes out.
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.55f, 0.0f});
            const float work = passage.birth ? Wave(passage.age, 0.0f, 0.3f, 0.9f, 1.4f) : Wave(passage.age, 0.0f, 0.3f, 0.9f, 1.6f);
            DrawGlow(view, heart, height * 1.2f, {255, 105, 30, 255}, (0.25f + 0.30f * night) * work);
            const float flash = passage.birth ? Wave(passage.age, 0.85f, 0.95f, 1.0f, 1.45f) : Wave(passage.age, 0.0f, 0.06f, 0.1f, 0.5f);
            DrawGlow(view, heart, height * 1.1f, {255, 205, 130, 255}, 0.8f * flash);
        }

        // The body becomes small paper lanterns that people let go into the sky. At its birth, they come back down.
        void drawSkyLanterns(const FrameView &view, const Passage &passage, const float night, const bool light) {
            const float height = passage.height;
            const auto level = static_cast<float>(passage.level);
            for (int k = 0; k < 12 + 13 * passage.level; ++k) {
                const Particle lamp = passage.birth ? fromBody(passage, k, 0.0f, 0.70f, 0.70f) : fromBody(passage, k, 0.05f, 0.90f, 1.05f);
                if (!lamp.alive()) {
                    continue;
                }
                const float away = passage.birth ? 1.0f - lamp.life : lamp.life; // From the body to the sky.
                const float swing = lamp.turn + (passage.birth ? 4.5f : 1.8f) * away;
                const float radius = (passage.birth ? 0.22f + 0.07f * level : 0.12f + 0.07f * level) * std::pow(away, 0.7f);
                const float up = (0.55f + 0.28f * level) * (0.45f + 0.75f * lamp.random) * std::pow(away, 1.5f);
                const Vector3 foot = Vector3Add(lamp.origin, Around(swing, radius, up));
                const float size = height * (0.050f + 0.045f * lamp.random) * (0.55f + 0.45f * std::sin(PI * std::min(away * 1.4f, 0.5f)));
                const float shine = passage.birth ? std::min(lamp.life * 5.0f, 1.0f) * (1.0f - 0.5f * lamp.life)
                                                  : std::min(lamp.life * 7.0f, 1.0f) * (1.0f - lamp.life * lamp.life);
                const Color color = k % 4 == 3 ? LanternPink : LanternGold;
                // Narrow at its foot, round at its top.
                const std::array points{foot, Vector3Add(foot, {0.0f, size * 0.7f, 0.0f}), Vector3Add(foot, {0.0f, size * 1.5f, 0.0f}),
                                        Vector3Add(foot, {0.0f, size * 1.9f, 0.0f})};
                std::array widths{size * 0.8f, size * 1.5f, size * 1.7f, size * 0.7f};
                if (!light) {
                    DrawBand(view, points, widths, Fade(Color{225, 60, 70, 255}, 0.75f * shine));
                    continue;
                }
                DrawGlow(view, points[1], size * 5.0f, color, (0.30f + 0.25f * night) * shine);
                DrawBand(view, points, widths, Fade(color, shine));
                DrawGlow(view, Vector3Add(foot, {0.0f, size * 0.5f, 0.0f}), size * 1.1f, Color{255, 245, 215, 255}, shine);
            }
            if (!light) {
                return;
            }
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, height * 0.6f, 0.0f});
            const float work = passage.birth ? Wave(passage.age, 0.1f, 0.7f, 1.0f, 1.6f) : Wave(passage.age, 0.0f, 0.25f, 0.8f, 1.6f);
            DrawGlow(view, heart, height * 2.2f, LanternPink, (0.14f + 0.20f * night) * work);
            const float flash = passage.birth ? Wave(passage.age, 0.75f, 0.95f, 1.0f, 1.50f) : Wave(passage.age, 0.0f, 0.08f, 0.12f, 0.6f);
            DrawGlow(view, heart, height * 1.5f, LanternGold, 0.7f * flash);
        }

        // The usual aliens come and go in a beam with the color of their team.
        void drawLight(const FrameView &view, const Passage &passage, const float night) {
            const float beam = passage.birth ? Wave(passage.age, 0.0f, 0.35f, 0.8f, 1.5f)
                                             : Wave(passage.age, 0.0f, 0.4f, 1.0f, 1.8f);
            const float shine = 0.45f + 0.25f * night;
            const float tall = 0.9f + 0.35f * static_cast<float>(passage.level);
            drawBeam(view, passage.feet, tall, 0.42f * (0.4f + 0.6f * beam), passage.color, shine * beam);
            drawBeam(view, passage.feet, tall * 0.8f, 0.14f, ColorBrightness(passage.color, 0.6f), 1.2f * shine * beam);
            DrawGlow(view, Vector3Add(passage.feet, {0.0f, 0.05f, 0.0f}), 0.7f, passage.color, shine * beam);
            for (int k = 0; k < 10 + 8 * passage.level; ++k) {
                const Particle mote = fromBody(passage, k, 0.0f, 1.0f, 0.75f);
                if (mote.alive()) {
                    const Vector3 position = Vector3Add(passage.feet, Around(mote.turn + 3.0f * mote.life, 0.08f + 0.10f * mote.random, tall * mote.life));
                    DrawGlow(view, position, 0.032f, passage.color, 1.8f * mote.fade());
                }
            }
        }

        // Without a fight, the body turns into a few slow motes.
        void drawPeace(const FrameView &view, const Passage &passage, const float night) {
            const Vector3 heart = Vector3Add(passage.feet, {0.0f, passage.height * 0.5f, 0.0f});
            DrawGlow(view, heart, passage.height * 2.0f, passage.color, (0.12f + 0.20f * night) * Wave(passage.age, 0.0f, 0.6f, 1.1f, 2.0f));
            for (int k = 0; k < 14 + 10 * passage.level; ++k) {
                const Particle mote = fromBody(passage, k, 0.15f, 1.3f, 0.95f);
                if (mote.alive()) {
                    const Vector3 position = Vector3Add(mote.origin, Around(mote.turn + 2.0f * mote.life, 0.08f * mote.life,
                                                                            passage.height * (0.4f + 0.5f * mote.random) * mote.life));
                    DrawGlow(view, position, 0.026f, passage.color, 1.5f * mote.fade());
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
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const auto &passage: passages) {
            if (passage.element == Element::Forge && !passage.peaceful) {
                drawForgeSteam(view, passage, night);
            }
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &passage: passages) {
            drawSmoke(view, passage);
            if (passage.element == Element::Fire && !passage.peaceful) {
                drawFireSparks(view, passage, night, false);
            } else if (passage.element == Element::Forge && !passage.peaceful) {
                drawForgeSparks(view, passage, night, false);
            } else if (passage.element == Element::Lantern && !passage.peaceful) {
                drawSkyLanterns(view, passage, night, false);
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
            } else if (passage.element == Element::Forge) {
                drawForgeSparks(view, passage, night, true);
            } else if (passage.element == Element::Lantern) {
                drawSkyLanterns(view, passage, night, true);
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
                strength = 0.7f * Wave(age, 0.0f, 0.6f, 1.1f, 2.0f);
            } else if (passage.element == Element::Fire || passage.element == Element::Forge) {
                color = {1.0f, 0.46f, 0.15f};
                strength = passage.birth ? Wave(age, 0.0f, 0.5f, 1.0f, 1.65f) : Wave(age, 0.0f, 0.4f, 0.9f, 1.7f);
                strength *= (1.2f + 0.6f * level) * flicker;
            } else if (passage.element == Element::Storm) {
                color = {0.35f, 0.85f, 1.0f};
                const float strike = passage.birth ? Wave(age, BoltFall, BoltFall + 0.02f, BoltFall + 0.2f, BoltFall + 0.5f)
                                                   : 0.7f * Wave(age, LastSpark, LastSpark + 0.03f, LastSpark + 0.12f, LastSpark + 0.35f);
                const float glow = passage.birth ? Wave(age, 0.0f, 0.2f, 1.1f, 1.65f) : Wave(age, 0.0f, 0.4f, 0.9f, 1.6f);
                strength = (1.6f + 1.1f * level) * strike * flicker + (0.4f + 0.3f * level) * glow * flicker;
            } else if (passage.element == Element::Lantern) {
                color = {1.0f, 0.58f, 0.32f};
                strength = (0.8f + 0.4f * level) * (passage.birth ? Wave(age, 0.0f, 0.7f, 1.0f, 1.65f) : Wave(age, 0.0f, 0.2f, 0.9f, 1.7f));
            } else {
                strength = 1.3f * (passage.birth ? Wave(age, 0.0f, 0.4f, 0.8f, 1.5f) : Wave(age, 0.0f, 0.4f, 1.0f, 1.8f));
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
            const int level = std::max({FireLevel(corpse.motion), StormLevel(corpse.motion), ForgeLevel(corpse.motion)});
            if (corpse.peaceful || level == 0 || corpse.age < 0.0f) {
                continue;
            }
            marks.push_back({
                .position = view.corpseFeet(corpse),
                .radius = 0.22f + 0.06f * static_cast<float>(level),
                .strength = Wave(corpse.age, 0.0f, 1.0f, 4.2f, scene::MarkDuration),
                .heat = Wave(corpse.age, 0.0f, 0.8f, 1.2f, 4.7f),
                .storm = StormLevel(corpse.motion) > 0
            });
        }
        return marks;
    }
}
