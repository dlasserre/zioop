#include "zioop/gui/world/pond/pond_water.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/world/pond/pond_impacts.hpp"
#include "zioop/gui/world/water_effects.hpp"

import std;

namespace gui::world {
    void PondWater::load(const std::function<void()> &loaded) {
        const auto path = assets::assetPath("pond/Waterfall.glb");
        m_fall = LoadModel(path.c_str());
        loaded();
        m_pebbles = LoadTexture(assets::assetPath("pond/Pebbles.jpg").c_str());
        if (m_fall.meshCount == 0 || m_pebbles.id == 0) {
            throw std::runtime_error("Unable to load the waterfall");
        }
        GenTextureMipmaps(&m_pebbles);
        SetTextureFilter(m_pebbles, TEXTURE_FILTER_ANISOTROPIC_16X);
        SetTextureWrap(m_pebbles, TEXTURE_WRAP_REPEAT);
        loaded();

        m_waterShader = loadWaterShader("pond.fs");
        m_waterTimeLoc = GetShaderLocation(m_waterShader, "time");
        m_waterFrameLoc = GetShaderLocation(m_waterShader, "frame");
        m_waterImpactsLoc = GetShaderLocation(m_waterShader, "impacts");
        m_fallShader = loadWaterShader("fall.fs");
        m_fallTimeLoc = GetShaderLocation(m_fallShader, "time");
        m_material = LoadMaterialDefault();
    }

    void PondWater::unload() {
        UnloadModel(m_fall);
        UnloadTexture(m_pebbles);
        UnloadShader(m_waterShader);
        UnloadShader(m_fallShader);
        if (m_scene.id != 0) {
            UnloadRenderTexture(m_scene);
            m_scene = {};
        }
        m_material.maps[MATERIAL_MAP_DIFFUSE].texture = {};
        UnloadMaterial(m_material);
    }

    void PondWater::drawBed(const render::Lighting &lighting, const std::span<const Mesh> meshes) const {
        Material material = m_material;
        std::array<MaterialMap, 12> maps{};
        maps[MATERIAL_MAP_DIFFUSE] = {m_pebbles, WHITE, 0.0f};
        material.maps = maps.data();
        for (const Mesh &bed: meshes) {
            lighting.drawMesh(bed, material, MatrixIdentity());
        }
    }

    void PondWater::copyScene() const {
        const int width = GetRenderWidth(), height = GetRenderHeight();
        if (m_scene.texture.width != width || m_scene.texture.height != height) {
            if (m_scene.id != 0) {
                UnloadRenderTexture(m_scene);
            }
            m_scene = LoadRenderTexture(width, height);
            SetTextureFilter(m_scene.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(m_scene.texture, TEXTURE_WRAP_CLAMP);
        }
        constexpr int colorBuffer = 0x4000;
        rlDrawRenderBatchActive();
        const unsigned int target = rlGetActiveFramebuffer();
        rlBindFramebuffer(RL_READ_FRAMEBUFFER, target);
        rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, m_scene.id);
        rlBlitFramebuffer(0, 0, width, height, 0, 0, width, height, colorBuffer);
        rlEnableFramebuffer(target);
    }

    void PondWater::drawSurface(const render::Lighting &lighting, const std::span<const Mesh> meshes, const Vector2 origin, const float time) const {
        copyScene();
        lighting.shareWith(m_waterShader);
        SetShaderValue(m_waterShader, m_waterTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        const Vector4 frame{origin.x, origin.y, std::sin(PondBasin::ANGLE), std::cos(PondBasin::ANGLE)};
        SetShaderValue(m_waterShader, m_waterFrameLoc, &frame, SHADER_UNIFORM_VEC4);
        SetShaderValueV(m_waterShader, m_waterImpactsLoc, POND_IMPACTS.data(), SHADER_UNIFORM_VEC3, static_cast<int>(POND_IMPACTS.size()));

        Material material = m_material;
        std::array<MaterialMap, 12> maps{};
        maps[MATERIAL_MAP_DIFFUSE] = {m_scene.texture, WHITE, 0.0f};
        material.maps = maps.data();
        material.shader = m_waterShader;
        for (const Mesh &surface: meshes) {
            DrawMesh(surface, material, MatrixIdentity());
        }
    }

    void PondWater::drawFall(const render::Lighting &lighting, const Matrix &transform, const float time) const {
        lighting.shareWith(m_fallShader);
        SetShaderValue(m_fallShader, m_fallTimeLoc, &time, SHADER_UNIFORM_FLOAT);
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        for (int i = 0; i < m_fall.meshCount; ++i) {
            Material material = m_fall.materials[m_fall.meshMaterial[i]];
            material.shader = m_fallShader;
            DrawMesh(m_fall.meshes[i], material, transform);
        }
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
    }
}
