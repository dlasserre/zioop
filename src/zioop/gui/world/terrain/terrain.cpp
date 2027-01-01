#include "zioop/gui/world/terrain/terrain.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/world/terrain/arena_layout.hpp"
#include "zioop/gui/world/terrain/ground_mesh.hpp"
#include "zioop/gui/world/terrain/islets.hpp"
#include "zioop/gui/world/terrain/lawn.hpp"
#include "zioop/gui/world/terrain/wild_layout.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr int CHUNK_CELLS = 16;
    }

    void Terrain::loadProps(const std::function<void()> &loaded) {
        m_scenery.load(loaded);
        m_grass.load();
        m_island.load();
        m_pond.load(loaded);
        m_fountain.load(loaded);
        m_flames.load(loaded);
    }

    void Terrain::unload() {
        clear();
        m_grass.unload();
        m_pond.unload();
        m_island.unload();
        m_fountain.unload();
        m_scenery.unload();
        m_flames.unload();
    }

    void Terrain::clear() {
        for (const Mesh &chunk: m_chunks) {
            UnloadMesh(chunk);
        }
        m_chunks.clear();
        m_grass.clear();
        m_pond.clear();
        m_island.clear();
        m_fountain.remove();
        m_scenery.clear();
        m_flames.clear();
        m_ground.resize(0, 0);
        if (m_material.maps != nullptr) {
            MemFree(m_material.maps);
            m_material = {};
        }
    }

    bool Terrain::ensure(const std::size_t width, const std::size_t height, const Texture2D texture) {
        if (width == 0 || height == 0) {
            return false;
        }
        if (width == m_ground.width() && height == m_ground.height() && !m_chunks.empty()) {
            return false;
        }

        clear();
        m_ground.resize(width, height);
        m_material = LoadMaterialDefault();
        SetMaterialTexture(&m_material, MATERIAL_MAP_DIFFUSE, texture);

        buildGround();
        furnish();
        return true;
    }

    void Terrain::buildGround() {
        const std::size_t width = m_ground.width(), height = m_ground.height();
        m_pond.settle(height, [this](const float x, const float z) { return m_ground.naturalHeightAt(x, z); });
        m_island.settle(width, height);
        m_island.pour(m_pond.basin().outlet(), m_pond.basin().level());

        const int endX = static_cast<int>(width) + Ground::MARGIN;
        const int endZ = static_cast<int>(height) + Ground::MARGIN;
        for (int cz = -Ground::MARGIN; cz < endZ; cz += CHUNK_CELLS) {
            for (int cx = -Ground::MARGIN; cx < endX; cx += CHUNK_CELLS) {
                m_chunks.push_back(buildGroundChunk(
                    m_ground,
                    cx, cz,
                    std::min(CHUNK_CELLS, endX - cx),
                    std::min(CHUNK_CELLS, endZ - cz)));
            }
        }

        const auto ground = [this](const float x, const float z) { return m_ground.heightAt(x, z); };
        m_pond.build(ground, m_island.brook().points(), [this](const float x, const float z) { return m_island.brook().distance(x, z); });
        m_island.build(ground);
    }

    void Terrain::furnish() {
        surroundWithFence(m_ground, m_scenery);
        lightArena(m_ground, m_scenery, m_flames);
        layArena(m_ground, m_scenery, m_fountain);
        surroundPond(m_ground, m_scenery);
        scatterSolids(m_ground, m_scenery);
        scatterPlants(m_ground, m_scenery);

        m_chunks.append_range(dressIslets(m_ground, m_scenery, m_grass));
        floatRocks(m_ground, m_scenery);
        sowLawn(m_ground, m_scenery, m_grass);
    }

    void Terrain::draw(const render::Lighting &lighting, const Camera3D &camera, const float time) const {
        m_pond.prepare(lighting, time);
        lighting.setMatte(1.0f);
        for (const Mesh &chunk: m_chunks) {
            lighting.drawMesh(chunk, m_material, MatrixIdentity());
        }
        lighting.setMatte(0.0f);
        m_island.draw(lighting);
        m_grass.draw(lighting, camera, time);
        m_scenery.draw(lighting, camera, time);
        m_pond.draw(lighting, camera, time);
        m_island.drawWater(lighting, time);
        m_fountain.draw(lighting, camera, time);
    }

    void Terrain::drawShadowCasters(const render::Lighting &lighting, const float time) const {
        m_scenery.drawShadowCasters(lighting, time);
        m_pond.drawShadowCasters(lighting, time);
        m_fountain.drawShadowCasters(lighting);
    }

    void Terrain::drawGlow(const Camera3D &camera, const float time, const float night) const {
        if (m_flames.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        m_pond.drawMist(camera, time, night);
        m_island.drawMist(camera, time, night);
        m_fountain.drawStreams(camera, time, night);
        m_flames.draw(camera, time, night);
    }

    void Terrain::collectLights(std::vector<render::PointLight> &lights, const float time, const float night) const {
        m_flames.collectLights(lights, time, night);
        m_fountain.collectLights(lights, time, night);
    }

    std::vector<audio::SoundSource> Terrain::soundSources() const {
        using Kind = audio::SoundSource::Kind;
        std::vector<audio::SoundSource> sources;
        if (m_chunks.empty()) {
            return sources;
        }
        const Vector2 fall = m_pond.basin().origin(), middle = m_ground.arenaCenter();
        sources.push_back({Kind::Cascade, {fall.x, 0.6f, fall.y}});
        if (m_ground.hasFountain()) {
            sources.push_back({Kind::Fountain, {middle.x, 0.5f, middle.y}});
        }
        const auto &stream = m_island.brook().points();
        for (std::size_t i = 1; i <= 4 && !stream.empty(); ++i) {
            sources.push_back({Kind::Brook, stream[(stream.size() - 1) * i / 4]});
        }
        for (const auto &flame: m_flames.all()) {
            sources.push_back({flame.torch ? Kind::Torch : Kind::Campfire, flame.position});
        }
        return sources;
    }

    std::optional<scene::Obstacle> Terrain::obstacle() const {
        constexpr float monster = 0.20f;
        if (!m_ground.hasFountain()) {
            return std::nullopt;
        }
        return scene::Obstacle{m_ground.arenaCenter(), Fountain::RADIUS + monster};
    }
}
