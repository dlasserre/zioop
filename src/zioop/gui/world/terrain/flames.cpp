#include "zioop/gui/world/terrain/flames.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::world {
    namespace {
        Texture2D loadFire(const std::string_view name) {
            const auto path = assets::assetPath("fire/" + std::string(name));
            Texture2D fire = LoadTexture(path.c_str());
            if (!IsTextureValid(fire)) {
                throw std::runtime_error("Unable to load texture " + path);
            }
            GenTextureMipmaps(&fire);
            SetTextureFilter(fire, TEXTURE_FILTER_TRILINEAR);
            return fire;
        }
    }

    float Flames::flicker(const float time, const float seed) {
        return 0.8f + 0.12f * std::sin(time * 9.0f + seed * 1.7f) + 0.08f * std::sin(time * 23.0f + seed * 3.1f);
    }

    void Flames::load(const std::function<void()> &loaded) {
        Image glow = GenImageGradientRadial(64, 64, 0.0f, WHITE, BLANK);
        m_glow = LoadTextureFromImage(glow);
        UnloadImage(glow);
        SetTextureFilter(m_glow, TEXTURE_FILTER_BILINEAR);

        m_torchFire = loadFire("torch.png");
        loaded();
        m_campFire = loadFire("campfire.png");
        loaded();
        const auto shaderPath = assets::assetPath("shaders/flame.fs");
        m_shader = LoadShader(nullptr, shaderPath.c_str());
        if (!IsShaderValid(m_shader)) {
            throw std::runtime_error("Unable to load shader " + shaderPath);
        }
        m_timeLoc = GetShaderLocation(m_shader, "time");
    }

    void Flames::unload() {
        if (m_glow.id != 0) {
            UnloadTexture(m_glow);
            UnloadTexture(m_torchFire);
            UnloadTexture(m_campFire);
            UnloadShader(m_shader);
            m_glow = m_torchFire = m_campFire = {};
            m_shader = {};
        }
    }

    void Flames::light(
        const Ground &ground,
        Scenery &scenery,
        const Scenery::Kind kind,
        const Vector3 position,
        const float height,
        const float angle
    ) {
        if (!scenery.place(kind, 0.0f, position, height, angle)) {
            return;
        }

        const bool torch = kind == Scenery::Kind::Torch;
        scenery.attachFlame(static_cast<int>(m_flames.size()));
        const float base = ground.heightAt(position.x, position.z);
        m_flames.push_back({
            .position = {position.x, base + (torch ? height * 1.2f : height * 0.9f), position.z},
            .foot = {position.x, base + (torch ? height * 0.85f : height * 0.08f), position.z},
            .torch = torch,
            .size = torch ? 0.32f : 0.7f,
            .lightRadius = torch ? 3.2f : 6.0f,
            .lightStrength = torch ? 1.0f : 1.6f
        });
    }

    void Flames::begin(const float time) const {
        SetShaderValue(m_shader, m_timeLoc, &time, SHADER_UNIFORM_FLOAT);
        BeginShaderMode(m_shader);
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    }

    void Flames::end() const {
        EndBlendMode();
        EndShaderMode();
    }

    void Flames::draw(const Camera3D &camera, const float time, const float night) const {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        drawFires(camera, time);
        drawHalos(camera, time, night);
        rlEnableDepthMask();
    }

    void Flames::drawFires(const Camera3D &camera, const float time) const {
        const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        const Vector3 cameraUp = Vector3CrossProduct(right, forward);
        const Vector3 up = Vector3Normalize(Vector3Lerp({0.0f, 1.0f, 0.0f}, cameraUp, 0.45f));

        begin(time);

        const auto drawFire = [&](const Texture2D &fire, const Vector3 foot, const Vector2 size, const int seed) {
            const bool mirrored = hash01(seed, 0, 823) < 0.5f;
            const float width = static_cast<float>(fire.width);
            const Rectangle source{
                mirrored ? width : 0.0f, 0.0f, mirrored ? -width : width, static_cast<float>(fire.height)
            };
            const Color start{static_cast<unsigned char>(hash01(seed, 1, 823) * 255.0f), 255, 255, 255};
            DrawBillboardPro(camera, fire, source, foot, up, size, {size.x * 0.5f, 0.0f}, 0.0f, start);
        };

        const Vector3 towardCamera = Vector3Normalize({-forward.x, 0.0f, -forward.z});
        for (std::size_t i = 0; i < m_flames.size(); ++i) {
            const auto &flame = m_flames[i];
            const int seed = static_cast<int>(i) * 2;
            if (flame.torch) {
                drawFire(m_torchFire, flame.foot, {0.38f, 0.42f}, seed);
                continue;
            }
            drawFire(m_campFire, flame.foot, {0.88f, 1.0f}, seed);
            drawFire(m_campFire, Vector3Add(flame.foot, Vector3Scale(towardCamera, 0.13f)), {0.56f, 0.56f}, seed + 1);
        }

        end();
    }

    void Flames::drawHalos(const Camera3D &camera, const float time, const float night) const {
        const float strength = 0.35f + 0.65f * night;
        BeginBlendMode(BLEND_ADDITIVE);

        for (std::size_t i = 0; i < m_flames.size(); ++i) {
            const auto &flame = m_flames[i];
            const float seed = static_cast<float>(i);
            const float pulse = flicker(time, seed);

            const Vector3 toCamera = Vector3Subtract(camera.position, flame.position);
            const float distance = std::max(Vector3Length(toCamera), 0.001f);
            const float forward = std::min(flame.size * 1.7f / distance, 0.6f);
            const Vector3 halo = Vector3Add(flame.position, Vector3Scale(toCamera, forward));
            DrawBillboard(camera, m_glow, halo, flame.size * (3.0f + 0.4f * pulse) * (1.0f - forward),
                          Fade(Color{255, 120, 40, 255}, 0.35f * strength * pulse));

            for (int k = 0; k < 6; ++k) {
                const float offset = hash01(static_cast<int>(i), k, 811);
                const float life = std::fmod(time * (0.45f + 0.3f * offset) + offset, 1.0f);
                const float sway = std::sin(time * 3.0f + offset * 20.0f) * 0.12f * flame.size;
                const Vector3 ember{
                    flame.position.x + sway + (offset - 0.5f) * 0.3f * flame.size,
                    flame.position.y + life * flame.size * 1.8f,
                    flame.position.z + std::cos(time * 2.3f + offset * 13.0f) * 0.12f * flame.size
                };
                DrawBillboard(camera, m_glow, ember, flame.size * 0.05f,
                              Fade(Color{255, 170, 70, 255}, (1.0f - life) * (0.5f + 0.5f * strength)));
            }
        }

        EndBlendMode();
    }

    void Flames::collectLights(std::vector<render::PointLight> &lights, const float time, const float night) const {
        const float base = 0.4f + 2.2f * night;
        for (std::size_t i = 0; i < m_flames.size(); ++i) {
            const auto &flame = m_flames[i];
            const float intensity = base * flame.lightStrength * flicker(time, static_cast<float>(i));
            lights.push_back({
                .position = flame.position,
                .color = Vector3Scale({1.0f, 0.48f, 0.16f}, intensity),
                .radius = flame.lightRadius
            });
        }
    }
}
