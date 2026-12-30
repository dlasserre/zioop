#include "zioop/gui/ambience.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/additive_scope.hpp"

import std;

namespace gui {
    namespace {
        struct Breed {
            const char *file;
            Color light; // At night.
        };

        constexpr std::array BREEDS{
            Breed{"butterflies/Butterfly_Azure.glb", {60, 190, 255, 255}},
            Breed{"butterflies/Butterfly_Lemon.glb", {255, 225, 90, 255}},
            Breed{"butterflies/Butterfly_Monarch.glb", {255, 150, 50, 255}}
        };

        constexpr int BUTTERFLIES = 20; // In each cloud.
        constexpr float BUTTERFLY_SIZE = 0.075f;

        constexpr Color GOLDEN{255, 190, 80, 255};
        constexpr Color MAGIC_BLUE{40, 215, 255, 255};
        constexpr Color MAGIC_VIOLET{175, 85, 255, 255};

        Vector2 flat(const Vector3 place) { return {place.x, place.z}; }

        // A small bright heart in a soft halo. From far away it stays a bright point.
        void drawPoint(const Camera3D &camera, const Texture2D glow, const Vector3 place, const float size,
                       const Color color, const float light) {
            const float seen = std::max(size, Vector3Distance(camera.position, place) * 0.0036f);
            DrawBillboard(camera, glow, place, seen * 6.0f, Fade(color, 0.40f * light));
            DrawBillboard(camera, glow, place, seen * 2.2f, Fade(color, light));
            DrawBillboard(camera, glow, place, seen, Fade(WHITE, light));
        }
    }

    void Ambience::load() {
        for (const Breed &breed: BREEDS) {
            m_breeds.push_back(loadModel(breed.file));
        }
    }

    void Ambience::unload() {
        for (LoadedModel &breed: m_breeds) {
            unloadModel(breed);
        }
        m_breeds.clear();
    }

    float Ambience::roll(const float from, const float to) {
        return std::uniform_real_distribution{from, to}(m_random);
    }

    void Ambience::settle(const Terrain &terrain, const std::size_t width, const std::size_t height) {
        const float w = static_cast<float>(width), h = static_cast<float>(height);
        m_motes.clear();
        m_clouds.clear();
        m_butterflies.clear();

        // One quarter of the board, beside the paths.
        m_zone = {0.76f * w - 0.5f, 0.26f * h - 0.5f};
        m_zoneRadius = 0.27f * std::min(w, h);

        const auto hang = [&](const Vector2 place, const float top, const bool magic) {
            const float up = roll(0.0f, 1.0f);
            const float size = roll(0.0f, 1.0f);
            m_motes.push_back({
                .home = {place.x, std::max(terrain.heightAt(place.x, place.y), 0.0f) + 0.12f + top * up * up, place.y},
                .seed = roll(0.0f, 100.0f),
                .size = 0.012f + 0.026f * size * size * size * size,
                .magic = magic
            });
        };
        for (int i = 0; i < 190; ++i) {
            const float angle = roll(0.0f, 2.0f * PI), far = m_zoneRadius * std::sqrt(roll(0.0f, 1.0f));
            hang({m_zone.x + far * std::cos(angle), m_zone.y + far * std::sin(angle)}, 1.3f, true);
        }
        // The others hang in small groups, on the board and around it.
        for (int group = 0; group < 44; ++group) {
            const Vector2 middle{roll(-4.0f, w + 3.0f), roll(-4.0f, h + 3.0f)};
            for (int i = 0; i < 9; ++i) {
                hang({middle.x + roll(-1.1f, 1.1f), middle.y + roll(-1.1f, 1.1f)}, 1.6f, false);
            }
        }

        // The bushes closest to three places: beside the zone, then along the side of the first view.
        std::vector<Vector3> bushes = terrain.bushes();
        const std::array wanted{Vector2{w + 0.6f, m_zone.y}, Vector2{0.7f * w, h + 0.6f}, Vector2{0.1f * w, h + 0.6f}};
        for (std::size_t i = 0; i < wanted.size() && !bushes.empty(); ++i) {
            const Vector3 bush = std::ranges::min(bushes, {}, [&](const Vector3 &top) {
                return Vector2Distance(flat(top), wanted[i]);
            });
            m_clouds.push_back({bush, i});
            for (int n = 0; n < BUTTERFLIES; ++n) {
                m_butterflies.push_back({i, roll(0.0f, 100.0f)});
            }
            std::erase_if(bushes, [&](const Vector3 &top) { return Vector3Distance(top, bush) < 2.0f; });
        }
    }

    void Ambience::update(const float time, const float night) {
        m_time = time;
        m_night = night;
    }

    void Ambience::prepare(Lighting &lighting) const {
        lighting.setMagic({m_zone.x, m_zone.y, m_zoneRadius, m_night});
    }

    void Ambience::collectLights(std::vector<PointLight> &lights) const {
        if (m_night < 0.05f) {
            return;
        }
        lights.push_back({
            .position = {m_zone.x, 1.2f, m_zone.y},
            .color = Vector3Scale({0.08f, 0.30f, 0.55f}, m_night),
            .radius = m_zoneRadius * 1.5f
        });
        for (const Cloud &cloud: m_clouds) {
            const Vector4 color = ColorNormalize(BREEDS[cloud.breed].light);
            lights.push_back({
                .position = {cloud.middle.x, cloud.middle.y + 0.35f, cloud.middle.z},
                .color = Vector3Scale({color.x, color.y, color.z}, 0.8f * m_night),
                .radius = 1.3f
            });
        }
    }

    // Each one turns above the bush on its own way.
    Vector3 Ambience::placeOf(const Butterfly &butterfly, const float time) const {
        const Vector3 &middle = m_clouds[butterfly.cloud].middle;
        const float s = butterfly.seed;
        const float share = std::fmod(s, 1.0f);
        const float way = std::fmod(s, 2.0f) < 1.0f ? 1.0f : -1.0f;
        const float t = way * time * (0.55f + 0.35f * share) + s;
        const float reach = 0.10f + 0.24f * share;
        return {
            middle.x + reach * std::sin(t) + 0.09f * std::sin(t * 2.7f + s),
            middle.y + 0.03f + 0.34f * std::fmod(s * 7.3f, 1.0f) + 0.05f * std::sin(t * 1.9f) + 0.012f * std::sin(time * 11.0f + s),
            middle.z + reach * std::cos(t) + 0.09f * std::cos(t * 2.3f + s * 2.0f)
        };
    }

    void Ambience::draw(const Lighting &lighting, const Camera3D &camera) const {
        const std::array<float, 4> shine{0.35f * m_night, 0.35f * m_night, 0.35f * m_night, 0.35f * m_night};
        for (const Butterfly &butterfly: m_butterflies) {
            const Vector3 place = placeOf(butterfly, m_time);
            if (!lighting.sees(place, BUTTERFLY_SIZE)) {
                continue;
            }
            Vector3 ahead = Vector3Subtract(placeOf(butterfly, m_time + 0.06f), place);
            ahead.y *= 0.4f;
            const Matrix turn = MatrixRotateXYZ({-std::atan2(ahead.y, std::hypot(ahead.x, ahead.z)), std::atan2(ahead.x, ahead.z), 0.0f});
            const Matrix transform = MatrixMultiply(MatrixMultiply(MatrixScale(BUTTERFLY_SIZE, BUTTERFLY_SIZE, BUTTERFLY_SIZE), turn),
                                                    MatrixTranslate(place.x, place.y, place.z));
            const float beat = m_time * (44.0f + 10.0f * std::sin(butterfly.seed)) + butterfly.seed * 40.0f;
            lighting.setFlap({0.35f + 0.9f * std::sin(beat), 0.7f * std::cos(beat), 0.15f, 0.0f});
            const std::size_t breed = m_clouds[butterfly.cloud].breed;
            const Color color = ColorLerp(WHITE, BREEDS[breed].light, 0.75f * m_night);
            lighting.drawModel(m_breeds[breed].at(Vector3Distance(camera.position, place) * 1.8f), transform, color, shine);
        }
        lighting.setFlap({});
    }

    void Ambience::drawGlow(const Camera3D &camera, const Texture2D glow) const {
        const render::AdditiveScope additive;
        for (const Mote &mote: m_motes) {
            const float s = mote.seed;
            const Vector3 place{
                mote.home.x + 0.07f * std::sin(m_time * 0.31f + s) + 0.03f * std::sin(m_time * 0.83f + s * 3.0f),
                mote.home.y + 0.06f * std::sin(m_time * 0.40f + s * 2.0f),
                mote.home.z + 0.07f * std::cos(m_time * 0.27f + s * 1.7f)
            };
            // It lights up and dies slowly, not with the others.
            const float breath = 0.5f + 0.5f * std::sin(m_time * (0.5f + 0.006f * s) + s * 5.0f);
            const float light = (0.12f + 0.88f * breath * breath) * (mote.magic ? 1.0f : 0.85f);
            const Color color = !mote.magic ? GOLDEN : std::fmod(s, 1.0f) < 0.35f ? MAGIC_VIOLET : MAGIC_BLUE;
            drawPoint(camera, glow, place, mote.size, color, light);
        }
        for (const Butterfly &butterfly: m_butterflies) {
            if (m_night > 0.05f) {
                DrawBillboard(camera, glow, placeOf(butterfly, m_time), BUTTERFLY_SIZE * 3.0f,
                              Fade(BREEDS[m_clouds[butterfly.cloud].breed].light, 0.30f * m_night));
            }
        }
    }
}
