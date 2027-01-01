#include "zioop/gui/world/pond/pond.hpp"

#include <raymath.h>

#include "zioop/gui/world/pond/pond_mist.hpp"
#include "zioop/gui/world/water_effects.hpp"

import std;

namespace gui::world {
    void Pond::load(const std::function<void()> &loaded) {
        constexpr std::array<std::string_view, static_cast<std::size_t>(PondItem::Count)> names{
            "Falaise", "Epave", "Coffre", "Nenuphar_1", "Nenuphar_2", "Nenuphar_3", "Lotus_1", "Lotus_2", "Lotus_3",
            "Roseau_1", "Roseau_2", "Roseau_3", "Koi_1", "Koi_2", "Koi_3", "Koi_4"
        };
        for (std::size_t i = 0; i < names.size(); ++i) {
            m_models[i] = assets::loadModel(std::format("etang/{}.glb", names[i]));
            loaded();
        }
        m_water.load(loaded);
        m_puff = loadPuff();
    }

    void Pond::unload() {
        clear();
        for (auto &model: m_models) {
            assets::unloadModel(model);
        }
        m_water.unload();
        UnloadTexture(m_puff);
    }

    void Pond::clear() {
        if (m_ready) {
            unloadPondMeshes(m_meshes);
        }
        m_ready = false;
        m_dressing = {};
    }

    void Pond::build(const PondBasin::Heights &ground, const std::vector<Vector3> &stream, const PondBasin::Heights &brook) {
        m_meshes = buildPondMeshes(m_basin, ground, stream, brook);
        m_dressing = dressPond(m_basin, ground);
        m_ready = true;
    }

    void Pond::drawItem(const render::Lighting &lighting, const PlacedPondItem &placed, const float distance) const {
        const auto &model = m_models[static_cast<std::size_t>(placed.item)];
        const Matrix transform = placed.transform();
        if (!lighting.sees(model.bounds, transform)) {
            return;
        }
        const bool large = placed.item == PondItem::Cliff || placed.item == PondItem::Wreck;
        lighting.drawModel(model.at(large && distance < 22.0f ? 0.0f : distance), transform);
    }

    void Pond::drawFish(const render::Lighting &lighting, const PondFish &fish, const float distance) const {
        lighting.setSwim(fish.stroke);
        drawItem(lighting, fish.body, distance);
        lighting.setSwim({});
    }

    void Pond::prepare(const render::Lighting &lighting, const float time) const {
        const Shader lit = lighting.shader();
        const Vector2 center = m_basin.center();
        const Vector4 water = m_ready ? Vector4{center.x, m_basin.level(), center.y, PondBasin::HALF.x + 0.7f} : Vector4{};
        SetShaderValue(lit, GetShaderLocation(lit, "pond"), &water, SHADER_UNIFORM_VEC4);
        SetShaderValue(lit, GetShaderLocation(lit, "pondTime"), &time, SHADER_UNIFORM_FLOAT);
    }

    void Pond::draw(const render::Lighting &lighting, const Camera3D &camera, const float time) const {
        if (!m_ready) {
            return;
        }
        const auto away = [&](const PlacedPondItem &placed) { return Vector3Distance(placed.position, camera.position); };
        for (const auto &placed: m_dressing.still) {
            const bool reed = placed.item >= PondItem::ReedA && placed.item <= PondItem::ReedC;
            lighting.setSway(reed ? 0.8f : 0.0f, time);
            drawItem(lighting, placed, away(placed));
        }
        lighting.setSway(0.0f, time);

        const Vector2 center = m_basin.center();
        if (lighting.sees({center.x, m_basin.level(), center.y}, PondBasin::HALF.x + 0.8f) || lighting.sees(m_meshes.brook, MatrixIdentity())) {
            lighting.setMatte(1.0f);
            m_water.drawBed(lighting, m_meshes.bed);
            lighting.setMatte(0.0f);
            for (const auto &fish: fishAt(m_basin, time)) {
                drawFish(lighting, fish, away(fish.body));
            }
            m_water.drawSurface(lighting, m_meshes.surface, m_basin.origin(), time);
            for (PlacedPondItem placed: m_dressing.floating) {
                placed.position.y += 0.004f * std::sin(time * 1.3f + placed.phase);
                placed.angle += 0.05f * std::sin(time * 0.35f + placed.phase);
                drawItem(lighting, placed, away(placed));
            }
        }
        m_water.drawFall(lighting, m_dressing.still.front().transform(), time);
    }

    void Pond::drawShadowCasters(const render::Lighting &lighting, const float time) const {
        if (!m_ready) {
            return;
        }
        constexpr float far = std::numeric_limits<float>::max();
        for (const auto &placed: m_dressing.still) {
            drawItem(lighting, placed, far);
        }
        for (const auto &placed: m_dressing.floating) {
            drawItem(lighting, placed, far);
        }
        for (const auto &fish: fishAt(m_basin, time)) {
            drawFish(lighting, fish, far);
        }
    }

    void Pond::drawMist(const Camera3D &camera, const float time, const float night) const {
        if (m_ready) {
            drawPondMist(m_basin, camera, m_puff, time, night);
        }
    }
}
