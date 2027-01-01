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

    // Size: the longest side of the monster, in cells.
    static void GroundMesh(ModelRender &mesh, const float targetSize) {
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
                // The graphics card starts from the resting shape, not from this pose.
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

    static int FindAnimation(
        const ModelRender &mesh,
        const std::string_view name,
        const std::string_view fallback = {}
    ) {
        if (mesh.animationCount == 0) {
            return -1;
        }

        // The fallback is only tried when no valid clip has the wanted name.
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

    static int FindBone(const Model &model, const std::string_view name) {
        const auto bones = std::span{model.bones, static_cast<std::size_t>(model.boneCount)};
        const auto it = std::ranges::find_if(bones, [&](const BoneInfo &bone) { return name == bone.name; });
        return it == bones.end() ? -1 : static_cast<int>(it - bones.begin());
    }

    // All the fire points, or none of them.
    static FireSockets FindFire(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        FireSockets fire;
        fire.crest[0] = find("fire_crest_0M");
        for (std::size_t i = 1; i < fire.crest.size(); ++i) {
            fire.crest[i] = find(std::format("fire_crest_{}{}", (i + 1) / 2, i % 2 == 1 ? 'L' : 'R'));
        }
        for (std::size_t i = 0; i < fire.back.size(); ++i) {
            fire.back[i] = find(std::format("fire_back_{}", i));
        }
        fire.nose = {find("fire_nose_L"), find("fire_nose_R")};
        const auto missing = [](const int bone) { return bone < 0; };
        const bool complete = std::ranges::none_of(fire.crest, missing) && std::ranges::none_of(fire.back, missing) &&
                              std::ranges::none_of(fire.nose, missing);
        fire.mouth = complete ? find("fire_mouth") : -1;
        return fire;
    }

    // All the bolt points, or none of them.
    static BoltSockets FindBolt(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        BoltSockets bolt;
        for (std::size_t i = 0; i < bolt.back.size(); ++i) {
            bolt.back[i] = find(std::format("bolt_back_{}", i));
        }
        bolt.antenna = {find("bolt_antenna_L"), find("bolt_antenna_R")};
        bolt.tail = find("bolt_tail");
        const auto missing = [](const int bone) { return bone < 0; };
        const bool complete = std::ranges::none_of(bolt.back, missing) && std::ranges::none_of(bolt.antenna, missing) &&
                              !missing(bolt.tail);
        bolt.mouth = complete ? find("bolt_mouth") : -1;
        return bolt;
    }

    // All the forge points, or none of them.
    static ForgeSockets FindForge(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        ForgeSockets forge{
            .steam = {find("forge_steam_L"), find("forge_steam_R")},
            .heart = find("forge_heart"),
            .fist = find("forge_fist_R")
        };
        const bool complete = std::ranges::min(forge.steam) >= 0 && forge.heart >= 0 && forge.fist >= 0;
        forge.mouth = complete ? find("forge_mouth") : -1;
        return forge;
    }

    // The flame and the mouth, or nothing. The other lights depend on the level.
    static LampSockets FindLamp(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        LampSockets lamp{.flame = find("lamp_flame"), .tip = find("flamme2")};
        for (const std::string_view name: {"lamp_hand_G", "lamp_hand_D"}) {
            if (const int bone = find(name); bone >= 0) {
                lamp.hands.push_back(bone);
            }
        }
        for (int bone = find("lamp_drop_0"); bone >= 0; bone = find(std::format("lamp_drop_{}", lamp.drops.size()))) {
            lamp.drops.push_back(bone);
        }
        lamp.mouth = lamp.flame >= 0 && lamp.tip >= 0 ? find("lamp_mouth") : -1;
        return lamp;
    }

    static void SmoothTexture(Texture2D &texture) {
        if (texture.width > 1 && texture.mipmaps <= 1) {
            GenTextureMipmaps(&texture);
            SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
            SetTextureFilter(texture, TEXTURE_FILTER_ANISOTROPIC_8X); // Only adds to the filter above.
        }
    }

    static std::expected<ModelRender, AssetError> LoadModelRender(
        const std::string_view name,
        const float targetSize = 0.45f,
        const bool detailed = false
    ) {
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
        smoothTextures(mesh.model);
        mesh.detailed = detailed;
        mesh.fire = FindFire(mesh.model);
        mesh.bolt = FindBolt(mesh.model);
        mesh.forge = FindForge(mesh.model);
        mesh.lamp = FindLamp(mesh.model);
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

    std::expected<AssetLibrary, AssetError> AssetLibrary::load(const std::function<void()> &loaded) {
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
                .path = "recolte/Pomme.glb",
                .options = {.scale = .11f, .zOffset = .095f}
            },{
                .type = core::Type::CAKE,
                .path = "recolte/Gateau.glb",
                .options = {.scale = .085f, .zOffset = .095f}
            },{
                .type = core::Type::MEAT,
                .path = "recolte/Gigot.glb",
                .options = {.scale = .10f, .zOffset = .095f}
            },{
                .type = core::Type::MAGIC_WATER,
                .path = "recolte/Fiole.glb",
                .options = {.scale = .10f, .zOffset = .095f}
            }
        }};

        AssetLibrary library;

        Image glow = GenImageGradientRadial(64, 64, 0.0f, WHITE, BLANK);
        library.m_glow = OwnedTexture{LoadTextureFromImage(glow)};
        UnloadImage(glow);
        SetTextureFilter(library.m_glow.get(), TEXTURE_FILTER_BILINEAR);

        for (const auto &model: model_resources) {
            auto resource = LoadModelRender(model.path).transform([&](const ModelRender &render) {
                ResourceModel newResource{
                    .resource = OwnedModel{render},
                    .scale = model.options.scale,
                    .zOffset = model.options.zOffset
                };
                const Vector2 range = PoseHeightRange(newResource.resource->model);
                newResource.minY = range.x;
                newResource.height = range.y - range.x;
                return newResource;
            });
            if (!resource) {
                return std::unexpected(std::move(resource).error());
            }
            library.m_resources.emplace(std::to_underlying(model.type), std::move(*resource));
            loaded();
        }

        constexpr std::array<std::string_view, static_cast<std::size_t>(HarvestProp::Count)> props{
            "Pommier_1", "Pommier_2", "Pommier_3", "Source", "Broche", "Table", "Rondin", "Pierre"
        };
        for (std::size_t i = 0; i < props.size(); ++i) {
            try {
                library.m_harvest[i] = OwnedProp{loadModel(std::format("recolte/{}.glb", props[i]), {"Fire", "Eau"})};
            } catch (const std::runtime_error &error) {
                return std::unexpected(AssetError{error.what()});
            }
            loaded();
        }

        const std::string path =
                std::string(GetApplicationDirectory()) + "assets/sol.jpg";

        library.m_ground = OwnedTexture{LoadTexture(path.c_str())};
        loaded();

        auto agent = LoadModelRender("Alien.gltf");
        if (!agent) {
            return std::unexpected(std::move(agent).error());
        }
        library.m_agent = OwnedModel{*agent};
        loaded();

        struct CreatureFile {
            std::string_view aiModel;
            std::size_t level; // First level with this look: the levels of one AI go up.
            std::string_view path;
            float size;
        };
        constexpr std::array<CreatureFile, 16> creatures{{
            {.aiModel = "claude", .level = 1, .path = "monstres/Claude_1.glb", .size = 0.42f},
            {.aiModel = "claude", .level = 2, .path = "monstres/Claude_2.glb", .size = 0.48f},
            {.aiModel = "claude", .level = 3, .path = "monstres/Claude_3.glb", .size = 0.56f},
            {.aiModel = "claude", .level = 4, .path = "monstres/Claude_4.glb", .size = 0.62f},
            {.aiModel = "gpt", .level = 1, .path = "monstres/Gpt_1.glb", .size = 0.42f},
            {.aiModel = "gpt", .level = 2, .path = "monstres/Gpt_2.glb", .size = 0.48f},
            {.aiModel = "gpt", .level = 3, .path = "monstres/Gpt_3.glb", .size = 0.55f},
            {.aiModel = "gpt", .level = 4, .path = "monstres/Gpt_4.glb", .size = 0.62f},
            {.aiModel = "bot", .level = 1, .path = "monstres/Bot_1.glb", .size = 0.42f},
            {.aiModel = "bot", .level = 2, .path = "monstres/Bot_2.glb", .size = 0.50f},
            {.aiModel = "bot", .level = 3, .path = "monstres/Bot_3.glb", .size = 0.59f},
            {.aiModel = "bot", .level = 4, .path = "monstres/Bot_4.glb", .size = 0.68f},
            {.aiModel = "alien", .level = 1, .path = "monstres/Alien_1.glb", .size = 0.44f},
            {.aiModel = "alien", .level = 2, .path = "monstres/Alien_2.glb", .size = 0.52f},
            {.aiModel = "alien", .level = 3, .path = "monstres/Alien_3.glb", .size = 0.62f},
            {.aiModel = "alien", .level = 4, .path = "monstres/Alien_4.glb", .size = 0.74f}
        }};
        for (const auto &[aiModel, level, file, size]: creatures) {
            auto body = LoadModelRender(file, size, true);
            if (!body) {
                return std::unexpected(std::move(body).error());
            }
            library.m_creatures.push_back({aiModel, level, OwnedModel{*body}});
            loaded();
        }

        for (const std::string_view rarity: {"Commune", "Rare", "Legendaire"}) {
            auto body = LoadModelRender(std::format("mystery/MysteryBox_{}.glb", rarity), 1.0f, true);
            if (!body) {
                return std::unexpected(std::move(body).error());
            }
            body->height /= body->scale; // The model is already at the size of the cell.
            body->scale = 1.0f;
            body->baseY = 0.0f;

            MysteryBoxModel box;
            constexpr std::array<std::string_view, 6> clips{"Spawn", "Idle", "Open", "Open_Idle", "Give", "Despawn"};
            for (std::size_t i = 0; i < clips.size(); ++i) {
                box.clips[i] = FindAnimation(*body, clips[i]);
            }
            box.core = FindBone(body->model, "box_core");
            box.gift = FindBone(body->model, "box_gift");
            box.body = OwnedModel{*body};
            if (box.core < 0 || box.gift < 0 || std::ranges::contains(box.clips, -1)) {
                return std::unexpected(AssetError{std::format("Incomplete mystery box: {}", rarity)});
            }
            library.m_mysteryBoxes.push_back(std::move(box));
            loaded();
        }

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
        loaded();

        return library;
    }

    // The family of an AI, from the first letters of its name. The models of OpenAI have several names.
    // The C++ bot of the project gives no name. All the others are lanterns.
    static std::string_view FindFamily(const std::string_view aiModel) {
        if (aiModel.empty()) {
            return "bot";
        }
        constexpr std::array<std::pair<std::string_view, std::string_view>, 9> families{{
            {"claude", "claude"},
            {"gpt", "gpt"},
            {"chatgpt", "gpt"},
            {"codex", "gpt"},
            {"openai", "gpt"},
            {"bot", "bot"},
            {"zioop", "bot"},
            {"c++", "bot"},
            {"cpp", "bot"}
        }};
        const auto sameLetter = [](const char left, const char right) {
            return left == static_cast<char>(std::tolower(static_cast<unsigned char>(right)));
        };
        for (const auto &[start, family]: families) {
            if (std::ranges::equal(start, aiModel.substr(0, start.size()), sameLetter)) {
                return family;
            }
        }
        return "alien";
    }

    const ModelRender &AssetLibrary::agent(const std::string_view aiModel, const std::size_t level) const {
        const std::string_view family = FindFamily(aiModel);
        const ModelRender *best = nullptr;
        for (const auto &creature: m_creatures) {
            if (creature.aiModel == family && (!best || creature.level <= level)) {
                best = &creature.body.get();
            }
        }
        return best ? *best : m_agent.get();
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
