#include "zioop/gui/world/terrain/scenery.hpp"

#include <raymath.h>

#include "zioop/gui/world/terrain/flames.hpp"

import std;

namespace gui::world {
    namespace {
        constexpr float SHADOW_REACH = 7.0f;
    }

    void Scenery::load(const std::function<void()> &loaded) {
        const auto add = [this, &loaded](const Kind kind, const std::string &name,
                                const std::initializer_list<std::string_view> emissive = {}) {
            m_props.push_back(assets::loadModel("nature/" + name + ".glb", emissive));
            m_kinds[static_cast<std::size_t>(kind)].push_back(m_props.size() - 1);
            loaded();
        };

        for (int i = 1; i <= 5; ++i) {
            add(Kind::Tree, "CommonTree_" + std::to_string(i));
            add(Kind::Pine, "PineTree_" + std::to_string(i));
        }
        for (int i = 1; i <= 3; ++i) {
            add(Kind::Birch, "BirchTree_" + std::to_string(i));
        }
        for (const char *name: {"Bush_1", "Bush_2", "BushBerries_1"}) {
            add(Kind::Bush, name);
        }
        for (int i = 1; i <= 7; ++i) {
            add(Kind::Rock, "Rock_" + std::to_string(i));
        }
        for (int i = 1; i <= 3; ++i) {
            add(Kind::Rock, "Rock_Moss_" + std::to_string(i));
        }
        for (const char *name: {"Grass", "Grass_2", "Grass_Short"}) {
            add(Kind::Grass, name);
        }
        for (const char *name: {"Flowers", "Plant_1", "Plant_2", "Plant_3"}) {
            add(Kind::Flower, name);
        }
        for (const char *name: {"TreeStump", "TreeStump_Moss", "WoodLog_Moss"}) {
            add(Kind::Deco, name);
        }
        add(Kind::Torch, "Torch", {"Fire"});
        add(Kind::Bonfire, "Bonfire_Lit", {"Fire"});
        for (int i = 1; i <= 3; ++i) {
            add(Kind::Fence, "Fence_" + std::to_string(i));
        }

        const auto addArena = [this, &loaded](const Kind kind, const std::string &name) {
            m_props.push_back(assets::loadModel("harvest/" + name + ".glb"));
            m_kinds[static_cast<std::size_t>(kind)].push_back(m_props.size() - 1);
            loaded();
        };
        for (int i = 1; i <= 3; ++i) {
            addArena(Kind::Slab, "Slab_" + std::to_string(i));
            addArena(Kind::Menhir, "Menhir_" + std::to_string(i));
        }
        addArena(Kind::Medallion, "Rosette");
    }

    void Scenery::clear() {
        m_instances.clear();
        m_footprints.clear();
    }

    void Scenery::unload() {
        for (auto &prop: m_props) {
            assets::unloadModel(prop);
        }
        m_props.clear();
        for (auto &kind: m_kinds) {
            kind.clear();
        }
    }

    const std::vector<std::size_t> &Scenery::variants(const Kind kind) const {
        return m_kinds[static_cast<std::size_t>(kind)];
    }

    std::size_t Scenery::variant(const Kind kind, const float roll) const {
        const auto &choices = variants(kind);
        return choices[static_cast<std::size_t>(roll * static_cast<float>(choices.size())) % choices.size()];
    }

    std::vector<Scenery::Footprint> Scenery::footprintsAround(const Vector2 middle, const float reach) const {
        std::vector<Footprint> nearby;
        std::ranges::copy_if(m_footprints, std::back_inserter(nearby), [&](const Footprint &footprint) {
            return distanceTo(footprint, middle) < footprint.radius + reach;
        });
        return nearby;
    }

    float Scenery::distanceTo(const Footprint &footprint, const Vector2 position) {
        const Vector2 segment = Vector2Subtract(footprint.to, footprint.from);
        const float lengthSqr = Vector2LengthSqr(segment);
        const float t = lengthSqr > 0.0f
                            ? Clamp(Vector2DotProduct(Vector2Subtract(position, footprint.from), segment) / lengthSqr, 0.0f, 1.0f)
                            : 0.0f;
        return Vector2Distance(position, Vector2Add(footprint.from, Vector2Scale(segment, t)));
    }

    bool Scenery::blocked(const Vector2 position, const float radius) const {
        return std::ranges::any_of(m_footprints, [&](const Footprint &footprint) {
            return distanceTo(footprint, position) < radius + footprint.radius;
        });
    }

    bool Scenery::place(
        const Kind kind,
        const float roll,
        const Vector3 position,
        const float height,
        const float angle
    ) {
        if (variants(kind).empty()) {
            return false;
        }

        const auto index = variant(kind, roll);
        const auto &bounds = m_props[index].bounds;
        const float modelHeight = std::max(bounds.max.y - bounds.min.y, 0.0001f);
        return placeScaled(kind, index, position, height / modelHeight, angle);
    }

    Scenery::Settling Scenery::settlingOf(const Kind kind, const float halfWidth) {
        switch (kind) {
            case Kind::Tree:
            case Kind::Birch:
            case Kind::Pine: return {halfWidth * 0.3f, true, true};
            case Kind::Rock: return {halfWidth * 0.85f, true, true};
            case Kind::Bush: return {halfWidth * 0.8f, true, true};
            case Kind::Deco:
            case Kind::Menhir: return {halfWidth * 0.7f, true, true};
            case Kind::Torch: return {std::max(halfWidth, 0.08f), true, true};
            case Kind::Bonfire: return {halfWidth, true, true};
            case Kind::Fence: return {0.0f, false, true};
            case Kind::Slab: return {halfWidth * 0.85f, true, false};
            case Kind::Medallion: return {halfWidth, true, false};
            case Kind::Grass:
            case Kind::Flower: return {halfWidth * 0.4f, false, false};
            case Kind::Count: break;
        }
        return {0.0f, true, true};
    }

    bool Scenery::placeScaled(
        const Kind kind,
        const std::size_t index,
        const Vector3 position,
        const float scale,
        const float angle
    ) {
        const auto &bounds = m_props[index].bounds;
        const float halfWidth = std::max(bounds.max.x - bounds.min.x, bounds.max.z - bounds.min.z) * 0.5f * scale;

        const auto [footprint, solid, castsShadow] = settlingOf(kind, halfWidth);
        const Vector2 center{position.x, position.z};
        const bool structure = kind == Kind::Torch || kind == Kind::Bonfire || kind == Kind::Fence
                               || kind == Kind::Medallion;
        const float room = m_ground.island().outline().inside(center.x, center.y);
        if (room < (kind == Kind::Tree || kind == Kind::Birch || kind == Kind::Pine ? 1.0f : halfWidth + 0.15f)) {
            return false;
        }
        if (!structure && blocked(center, footprint)) {
            return false;
        }
        if (solid) {
            m_footprints.push_back({center, center, footprint});
        }

        const bool paving = kind == Kind::Slab || kind == Kind::Medallion;
        const float ground = m_ground.heightAt(position.x, position.z)
                             - (kind == Kind::Medallion ? 0.007f : paving ? 0.004f : 0.0f);
        Matrix rotation = MatrixRotateY(angle);
        if (kind == Kind::Rock || kind == Kind::Deco || paving) {
            constexpr Vector3 up{0.0f, 1.0f, 0.0f};
            const Quaternion tilt = QuaternionFromVector3ToVector3(up, m_ground.normalAt(position.x, position.z));
            rotation = MatrixMultiply(rotation, QuaternionToMatrix(tilt));
        }
        const Matrix transform = MatrixMultiply(
            MatrixMultiply(MatrixScale(scale, scale, scale), rotation),
            MatrixTranslate(position.x, ground - bounds.min.y * scale, position.z)
        );

        m_instances.push_back({
            .prop = index,
            .transform = transform,
            .castsShadow = castsShadow && m_ground.outsideDistance(position.x, position.z) < SHADOW_REACH,
            .sways = kind == Kind::Grass || kind == Kind::Flower
        });
        return true;
    }

    void Scenery::placeAloft(
        const Kind kind,
        const float roll,
        const Vector3 position,
        const float height,
        const Matrix &rotation
    ) {
        const auto index = variant(kind, roll);
        const auto &bounds = m_props[index].bounds;
        const float scale = height / std::max(bounds.max.y - bounds.min.y, 0.0001f);
        const Matrix standing = MatrixMultiply(MatrixTranslate(0.0f, -bounds.min.y, 0.0f), MatrixScale(scale, scale, scale));
        m_instances.push_back({
            .prop = index,
            .transform = MatrixMultiply(MatrixMultiply(standing, rotation), MatrixTranslate(position.x, position.y, position.z)),
            .castsShadow = false
        });
    }

    void Scenery::drawInstance(
        const render::Lighting &lighting,
        const Instance &instance,
        const float time,
        const float distance
    ) const {
        const auto &prop = m_props[instance.prop];
        if (!lighting.sees(prop.bounds, instance.transform)) {
            return;
        }

        if (instance.flame < 0) {
            lighting.drawModel(prop.at(distance), instance.transform, WHITE, prop.emissive);
            return;
        }

        const float seed = static_cast<float>(instance.flame);
        if (prop.animationCount > 0) {
            const ModelAnimation &animation = prop.animations[0];
            const int frame = static_cast<int>((time + seed * 0.37f) * 30.0f) % std::max(animation.frameCount, 1);
            UpdateModelAnimation(prop.model, animation, frame);
        }
        lighting.drawModel(prop.model, instance.transform, WHITE, prop.emissive, 0.7f + 0.6f * Flames::flicker(time, seed));
    }

    void Scenery::draw(const render::Lighting &lighting, const Camera3D &camera, const float time) const {
        bool swaying = false;
        for (const auto &instance: m_instances) {
            if (instance.sways != swaying) {
                swaying = instance.sways;
                lighting.setSway(swaying ? 1.0f : 0.0f, time);
            }
            const Vector3 position{instance.transform.m12, instance.transform.m13, instance.transform.m14};
            drawInstance(lighting, instance, time, Vector3Distance(position, camera.position));
        }
        lighting.setSway(0.0f, time);
    }

    void Scenery::drawShadowCasters(const render::Lighting &lighting, const float time) const {
        for (const auto &instance: m_instances) {
            if (instance.castsShadow) {
                drawInstance(lighting, instance, time, std::numeric_limits<float>::max());
            }
        }
    }

    std::vector<Vector3> Scenery::bushes() const {
        std::vector<Vector3> tops;
        for (const Instance &instance: m_instances) {
            const Matrix &place = instance.transform;
            if (std::ranges::contains(variants(Kind::Bush), instance.prop)
                && m_ground.island().outline().inside(place.m12, place.m14) > 0.0f) {
                const BoundingBox &bounds = m_props[instance.prop].bounds;
                const Vector3 middle = Vector3Lerp(bounds.min, bounds.max, 0.5f);
                tops.push_back(Vector3Transform({middle.x, bounds.max.y, middle.z}, place));
            }
        }
        return tops;
    }

    const assets::LoadedModel &Scenery::rock(const int seed) const {
        const auto &rocks = variants(Kind::Rock);
        return m_props[rocks[static_cast<std::size_t>(seed) % rocks.size()]];
    }
}
