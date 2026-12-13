#include "zioop/gui/assets/asset_library.hpp"

#include <raymath.h>

#include "zioop/gui/assets.hpp"

import std;
import zioop.core.types;


namespace gui::assets {
    static Vector2 PoseHeightRange(const Model &model) {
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

    static void GroundMesh(ModelRender &mesh) {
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
            mesh.scale = 0.45f / size;
        }

        Vector2 range{bounds.min.y, bounds.max.y};
        const int restPose = mesh.idleAnimation >= 0 ? mesh.idleAnimation : mesh.walkAnimation;
        if (restPose >= 0) {
            UpdateModelAnimation(mesh.model, mesh.animations[restPose], 0);
            range = PoseHeightRange(mesh.model);
        }

        mesh.baseY = -range.x * mesh.scale;
        mesh.height = (range.y - range.x) * mesh.scale;
        mesh.modelReady = modelReady;
    }

    static int FindAnimation(
        const ModelRender &mesh,
        const std::string_view name
    ) {
        if (mesh.animationCount == 0) {
            return -1;
        }

        for (int i = 0; i < mesh.animationCount; ++i) {
            const ModelAnimation &animation = mesh.animations[i];

            if (
                std::string_view(animation.name) == name &&
                animation.frameCount > 0 &&
                IsModelAnimationValid(mesh.model, animation)
            ) {
                return i;
            }
        }

        std::println(std::cerr, "Animation '{}' not found or invalid", name);
        return -1;
    }

    static std::expected<ModelRender, AssetError> LoadModelRender(const std::string_view name) {
        const auto asset = (
            std::filesystem::path(GetApplicationDirectory())
            / "assets"
            / std::format("{}", name)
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
        mesh.ritualAnimation = FindAnimation(mesh, "Dance");
        mesh.levelUpAnimation = FindAnimation(mesh, "Jump");
        mesh.deathAnimation = FindAnimation(mesh, "Death");

        GroundMesh(mesh);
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

    std::expected<AssetLibrary, AssetError> AssetLibrary::load() {
        struct ModelOptions {
            float scale;
            float zOffset;
        };

        struct ModelResource {
            core::Type type;
            std::string_view path;
            ModelOptions options;
        };

        constexpr std::array<ModelResource, 4> model_resources = {{
            {
                .type = core::Type::APPLE,
                .path = "apple/scene.gltf",
                .options = {.scale = .003f, .zOffset = .095f}
            },{
                .type = core::Type::CAKE,
                .path = "cake/scene.gltf",
                .options = {.scale = .010f, .zOffset = .095f}
            },{
                .type = core::Type::MEAT,
                .path = "meat/scene.gltf",
                .options = {.scale = .010f, .zOffset = .095f}
            },{
                .type = core::Type::MAGIC_WATER,
                .path = "water/scene.gltf",
                .options = {.scale = .10f, .zOffset = .095f}
            }
        }};

        AssetLibrary library;

        Image glow = GenImageGradientRadial(64, 64, 0.0f, WHITE, BLANK);
        library.m_glow = OwnedTexture{LoadTextureFromImage(glow)};
        UnloadImage(glow);
        SetTextureFilter(library.m_glow.get(), TEXTURE_FILTER_BILINEAR);

        for (const auto &model: model_resources) {
            auto resource = LoadModelRender(model.path).transform([&](const ModelRender &loaded) {
                ResourceModel newResource{
                    .resource = OwnedModel{loaded},
                    .scale = model.options.scale,
                    .zOffset = model.options.zOffset
                };
                newResource.minY = PoseHeightRange(newResource.resource->model).x;
                return newResource;
            });
            if (!resource) {
                return std::unexpected(std::move(resource).error());
            }
            library.m_resources.emplace(std::to_underlying(model.type), std::move(*resource));
        }

        const std::string path =
                std::string(GetApplicationDirectory()) + "assets/sol.jpg";

        library.m_ground = OwnedTexture{LoadTexture(path.c_str())};

        auto agent = LoadModelRender("Alien.gltf");
        if (!agent) {
            return std::unexpected(std::move(agent).error());
        }
        library.m_agent = OwnedModel{*agent};

        const std::pair<core::Type, const char *> inventoryIcons[] = {
            {core::Type::MEAT, "meat.png"},
            {core::Type::CAKE, "cake.png"},
            {core::Type::APPLE, "fruit.png"},
            {core::Type::MAGIC_WATER, "magic_water.png"}
        };
        for (const auto &[type, filename]: inventoryIcons) {
            const auto iconPath = (
                std::filesystem::path(GetApplicationDirectory()) / "assets" / "icons" / filename
            ).string();
            const auto texture = LoadTexture(iconPath.c_str());
            if (IsTextureValid(texture)) {
                SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
                library.m_inventoryIcons.emplace(std::to_underlying(type), OwnedTexture{texture});
            }
        }

        return library;
    }

    const ResourceModel *AssetLibrary::resource(const int type) const {
        const auto it = m_resources.find(type);
        return it != m_resources.end() ? &it->second : nullptr;
    }

    Texture2D AssetLibrary::inventoryIcon(const int type) const {
        const auto it = m_inventoryIcons.find(type);
        return it != m_inventoryIcons.end() ? it->second.get() : Texture2D{};
    }
}
