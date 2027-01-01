#include "zioop/gui/world/island/island.hpp"

#include <raymath.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/world/island/rock_mesh.hpp"

import std;

namespace gui::world {
    void Island::load() {
        const auto picture = [](const char *name) {
            Texture2D texture = LoadTexture(assets::assetPath(name).c_str());
            if (texture.id == 0) {
                throw std::runtime_error(std::format("Unable to load {}", name));
            }
            GenTextureMipmaps(&texture);
            SetTextureFilter(texture, TEXTURE_FILTER_ANISOTROPIC_16X);
            SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
            return texture;
        };
        m_stone = picture("island/Rock.jpg");
        m_relief = picture("island/Rock_Relief.jpg");

        const std::string fragment = "#version 330\n" + assets::readText("shaders/pond_light.glsl") + assets::readText("shaders/rock.fs");
        m_shader = LoadShaderFromMemory(assets::readText("shaders/pond.vs").c_str(), fragment.c_str());
        if (GetShaderLocation(m_shader, "texture2") < 0) {
            throw std::runtime_error("Unable to load shader rock.fs");
        }
        m_shader.locs[SHADER_LOC_MAP_NORMAL] = GetShaderLocation(m_shader, "texture2");
        m_material = LoadMaterialDefault();
        m_material.shader = m_shader;
        SetMaterialTexture(&m_material, MATERIAL_MAP_DIFFUSE, m_stone);
        SetMaterialTexture(&m_material, MATERIAL_MAP_NORMAL, m_relief);
        m_water.load();
    }

    void Island::unload() {
        clear();
        m_water.unload();
        if (m_shader.id != 0) {
            UnloadMaterial(m_material);
            m_shader = {};
        }
    }

    void Island::clear() {
        for (const Mesh &rock: m_rocks) {
            UnloadMesh(rock);
        }
        m_rocks.clear();
        m_water.clear();
        m_brook.clear();
        m_islets.clear();
    }

    void Island::settle(const std::size_t width, const std::size_t height) {
        m_outline.settle(width, height);
        m_islets = scatterIslets(m_outline.middle(), {static_cast<float>(width) * 0.5f, static_cast<float>(height) * 0.5f});
    }

    void Island::build(const Heights &ground) {
        const Vector2 middle = m_outline.middle();
        const HangingRock mainland{{middle.x, 0.0f, middle.y}, std::min(m_outline.reach(0.0f) * 0.62f, 12.0f), 1408, 260, 700};
        m_rocks = buildRockMeshes(mainland, [this](const float angle) { return m_outline.reach(angle); }, ground, m_brook.lip());
        m_water.build(m_brook);
        for (const Islet &islet: m_islets) {
            m_rocks.append_range(buildRockMeshes(
                {islet.position, islet.radius * 1.45f, 256, 120, 800 + islet.seed * 20},
                [&](const float angle) { return islet.edgeAt(angle); },
                [&](const float x, const float z) { return islet.topAt(x - islet.position.x, z - islet.position.z); },
                m_brook.lip()
            ));
        }
    }

    void Island::draw(const render::Lighting &lighting) const {
        lighting.shareWith(m_shader);
        for (const Mesh &rock: m_rocks) {
            DrawMesh(rock, m_material, MatrixIdentity());
        }
    }
}
