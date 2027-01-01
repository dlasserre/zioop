#include "zioop/gui/world/trails/trail_map.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float HEAL_START = 1.6f;
        constexpr float MARGIN = 1.0f;
        constexpr int WAVE_LEVEL = 3;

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
    }

    void TrailMap::load() {
        m_foot = makeBrush([](const float x, const float y) { return 1.0f - render::Ramp(std::hypot(x, y), 0.25f, 1.0f); });
        m_furrow = makeBrush([](const float x, const float y) {
            const float ridges = 0.72f + 0.28f * std::cos(y * 2.0f * PI / 0.68f);
            return ridges * (1.0f - render::Ramp(std::abs(y), 0.72f, 1.0f)) * (1.0f - render::Ramp(std::abs(x), 0.55f, 1.0f));
        });
        m_ring = makeBrush([](const float x, const float y) {
            const float away = (std::hypot(x, y) - 0.85f) / 0.08f;
            return std::exp(-away * away);
        });
    }

    void TrailMap::unload() {
        for (Texture2D *brush: {&m_foot, &m_furrow, &m_ring}) {
            UnloadTexture(*brush);
            *brush = {};
        }
        UnloadRenderTexture(m_map);
        m_map = {};
    }

    void TrailMap::settle(const std::size_t width, const std::size_t height) {
        UnloadRenderTexture(m_map);
        m_corner = {-0.5f - MARGIN, -0.5f - MARGIN};
        m_size = {static_cast<float>(width) + 2.0f * MARGIN, static_cast<float>(height) + 2.0f * MARGIN};
        const float detail = std::min(96.0f, 4096.0f / std::max(m_size.x, m_size.y));
        m_map = LoadRenderTexture(static_cast<int>(m_size.x * detail), static_cast<int>(m_size.y * detail));
        SetTextureFilter(m_map.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(m_map.texture, TEXTURE_WRAP_CLAMP);
    }

    void TrailMap::stamp(const Texture2D &brush, const TrailStep &step, const Vector2 size, const Color paint) const {
        const float detail = static_cast<float>(m_map.texture.width) / m_size.x;
        const Rectangle place{(step.place.x - m_corner.x) * detail, (step.place.z - m_corner.y) * detail, size.x * detail, size.y * detail};
        const float angle = std::atan2(step.place.z - step.last.z, step.place.x - step.last.x) * RAD2DEG;
        DrawTexturePro(brush, {0.0f, 0.0f, 64.0f, 64.0f}, place, {place.width * 0.5f, place.height * 0.5f}, angle, paint);
    }

    void TrailMap::stampFire(const TrailStep &step, const float start, const float healed, const float spread) const {
        const float wide = step.size * spread * step.grow(0.36f, 0.80f) * (step.rest ? 1.2f : 0.75f + 0.5f * hash01(step.seed, 0, 1303));
        stamp(m_foot, step, {wide, wide}, {
                  channel(start * (1.0f - healed)), 0, 0, channel(start * step.grow(0.55f, 1.0f) * std::exp(-step.age * step.grow(1.1f, 0.6f)))
              });
    }

    void TrailMap::stampEarth(const TrailStep &step, const float start, const float healed, const float spread) const {
        stamp(m_furrow, step, {(step.rest ? step.grow(1.1f, 1.2f) : 0.36f) * step.size, spread * step.grow(0.34f, 0.84f) * step.size}, {0, channel(start * step.grow(0.7f, 1.0f) * (1.0f - healed)), 0, 0});
    }

    void TrailMap::stampStorm(const TrailStep &step, const float start, const float spread) const {
        const float wide = step.size * spread * step.grow(0.42f, 1.10f);
        stamp(m_foot, step, {wide, wide}, {0, 0, channel(start * step.grow(0.6f, 1.0f) * (1.0f - step.age / TrailStep::DURATION)), 0});
    }

    void TrailMap::stampLight(const TrailStep &step, const float spread) const {
        const float wide = step.size * spread * step.grow(0.6f, 1.5f) * (0.35f + 0.45f * (1.0f - std::exp(-step.age * 5.0f)));
        const float wave = 0.3f + step.grow(0.8f, 2.2f) * step.age;
        stamp(m_foot, step, {wide, wide}, {0, 0, 0, channel(step.grow(0.5f, 1.0f) * std::exp(-step.age * 0.4f) * (1.0f - render::Ramp(step.age, 2.4f, TrailStep::DURATION)))});
        if (step.level >= WAVE_LEVEL && step.seed % 2 == 0 && !step.rest) {
            stamp(m_ring, step, {wave, wave}, {0, 0, 0, channel(0.6f * std::exp(-step.age * 2.2f))});
        }
    }

    void TrailMap::paint(const std::span<const TrailStep> steps, render::Lighting &lighting, const float time) const {
        if (m_map.id == 0) {
            return;
        }
        BeginTextureMode(m_map);
        ClearBackground(BLANK);
        rlSetBlendFactorsSeparate(RL_ONE, RL_ONE, RL_ONE, RL_ONE, RL_MAX, RL_MAX);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
        for (const TrailStep &step: steps) {
            const float healed = std::clamp((step.age - HEAL_START) / (TrailStep::DURATION - HEAL_START), 0.0f, 1.0f);
            const float start = std::min(step.age * (step.rest ? 1.5f : 8.0f), 1.0f);
            const float spread = step.rest ? step.grow(3.6f, 1.6f) : 1.0f;
            switch (step.trace) {
                case TrailTrace::Fire:
                    stampFire(step, start, healed, spread);
                    break;
                case TrailTrace::Earth:
                    stampEarth(step, start, healed, spread);
                    break;
                case TrailTrace::Storm:
                    stampStorm(step, start, spread);
                    break;
                case TrailTrace::Light:
                    stampLight(step, spread);
                    break;
            }
        }
        EndBlendMode();
        EndTextureMode();
        lighting.setTrails(m_map.texture, {m_corner.x, m_corner.y, m_size.x, m_size.y}, std::fmod(time, 1000.0f));
    }
}
