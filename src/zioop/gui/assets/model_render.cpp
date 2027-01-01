#include "zioop/gui/assets/model_render.hpp"

#include <raymath.h>

#include "zioop/gui/assets/model_loader.hpp"

import std;

namespace gui::assets {
    namespace {
        void GroundMesh(ModelRender &mesh, const float targetSize) {
            const bool modelReady = IsModelValid(mesh.model);

            if (mesh.modelReady) {
                return;
            }

            const auto bounds = GetModelBoundingBox(mesh.model);
            const float size = std::max({
                bounds.max.x - bounds.min.x,
                bounds.max.y - bounds.min.y,
                bounds.max.z - bounds.min.z
            });
            if (size > 0.0f) {
                mesh.scale = targetSize / size;
            }

            Vector2 range{bounds.min.y, bounds.max.y};
            const int restPose = mesh.idleAnimation >= 0 ? mesh.idleAnimation : mesh.walkAnimation;
            if (restPose >= 0) {
                UpdateModelAnimation(mesh.model, mesh.animations[restPose], 0);
                range = PoseHeightRange(mesh.model);
                if (mesh.detailed) {
                    for (const Mesh &part: std::span{mesh.model.meshes, static_cast<std::size_t>(mesh.model.meshCount)}) {
                        const int bytes = part.vertexCount * 3 * static_cast<int>(sizeof(float));
                        UpdateMeshBuffer(part, SHADER_LOC_VERTEX_POSITION, part.vertices, bytes, 0);
                        UpdateMeshBuffer(part, SHADER_LOC_VERTEX_NORMAL, part.normals, bytes, 0);
                    }
                }
            }

            mesh.baseY = -range.x * mesh.scale;
            mesh.height = (range.y - range.x) * mesh.scale;
            mesh.modelReady = modelReady;
        }

        void SmoothTexture(Texture2D &texture) {
            if (texture.width > 1 && texture.mipmaps <= 1) {
                GenTextureMipmaps(&texture);
                SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
                SetTextureFilter(texture, TEXTURE_FILTER_ANISOTROPIC_8X);
            }
        }
    }

    Vector2 PoseHeightRange(const Model &model) {
        Vector2 range{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()};
        for (int m = 0; m < model.meshCount; ++m) {
            const Mesh &mesh = model.meshes[m];
            const float *vertices = mesh.animVertices != nullptr ? mesh.animVertices : mesh.vertices;
            if (vertices == nullptr) {
                continue;
            }
            for (int v = 0; v < mesh.vertexCount; ++v) {
                const Vector3 point = Vector3Transform(
                    {vertices[v * 3], vertices[v * 3 + 1], vertices[v * 3 + 2]}, model.transform);
                range.x = std::min(range.x, point.y);
                range.y = std::max(range.y, point.y);
            }
        }
        return range;
    }

    int FindAnimation(
        const ModelRender &mesh,
        const std::string_view name,
        const std::string_view fallback
    ) {
        if (mesh.animationCount == 0) {
            return -1;
        }

        for (const std::string_view wanted: {name, fallback}) {
            if (wanted.empty()) {
                continue;
            }

            for (int i = 0; i < mesh.animationCount; ++i) {
                const ModelAnimation &animation = mesh.animations[i];

                if (
                    std::string_view(animation.name) == wanted &&
                    animation.frameCount > 0 &&
                    IsModelAnimationValid(mesh.model, animation)
                ) {
                    return i;
                }
            }
        }

        std::println(std::cerr, "Animation '{}' not found or invalid", name);
        return -1;
    }

    std::expected<ModelRender, AssetError> LoadModelRender(
        const std::string_view name,
        const float targetSize,
        const bool detailed
    ) {
        const auto asset = (
            std::filesystem::path(GetApplicationDirectory())
            / "assets"
            / name
        ).string();

        if (!FileExists(asset.c_str())) {
            return std::unexpected(AssetError{std::format("Unable to load GLTF file: {}", name)});
        }

        ModelRender mesh;
        mesh.model = ::LoadModel(asset.c_str());
        if (!IsModelValid(mesh.model)) {
            return std::unexpected(AssetError{std::format("Unable to load GLTF model: {}", name)});
        }
        correctMaterialColors(mesh.model);
        smoothTextures(mesh.model);
        mesh.detailed = detailed;
        mesh.fire = FindFireSockets(mesh.model);
        mesh.bolt = FindBoltSockets(mesh.model);
        mesh.forge = FindForgeSockets(mesh.model);
        mesh.lamp = FindLampSockets(mesh.model);
        if (detailed) {
            for (Material &material: std::span{mesh.model.materials, static_cast<std::size_t>(mesh.model.materialCount)}) {
                SmoothTexture(material.maps[MATERIAL_MAP_NORMAL].texture);
                SmoothTexture(material.maps[MATERIAL_MAP_ROUGHNESS].texture);
            }
        }

        mesh.animations =
                ::LoadModelAnimations(
                    asset.c_str(),
                    &mesh.animationCount
                );

        mesh.walkAnimation = FindAnimation(mesh, "Walk");
        mesh.idleAnimation = FindAnimation(mesh, "Idle");
        mesh.attackAnimation = FindAnimation(mesh, "Bite_Front");
        mesh.hitAnimation = FindAnimation(mesh, "HitRecieve");
        mesh.takeAnimation = FindAnimation(mesh, "Bite_InPlace");
        mesh.ritualAnimation = FindAnimation(mesh, "Ritual", "Dance");
        mesh.levelUpAnimation = FindAnimation(mesh, "Jump");

        GroundMesh(mesh, targetSize);
        return mesh;
    }

    void UnloadModelRender(const ModelRender &model) {
        if (model.animations) {
            UnloadModelAnimations(model.animations, model.animationCount);
        }
        if (model.model.meshes || model.model.materials) {
            UnloadModel(model.model);
        }
    }
}
