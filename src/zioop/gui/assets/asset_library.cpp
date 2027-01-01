#include "zioop/gui/assets/asset_library.hpp"

import std;
import zioop.core.types;

namespace gui::assets {
    namespace {
        struct ResourceFile {
            core::Type type;
            std::string_view path;
            float scale;
            float zOffset;
        };

        constexpr std::array<ResourceFile, 4> resourceFiles = {{
            {
                .type = core::Type::APPLE,
                .path = "recolte/Pomme.glb",
                .scale = .11f, .zOffset = .095f
            },{
                .type = core::Type::CAKE,
                .path = "recolte/Gateau.glb",
                .scale = .085f, .zOffset = .095f
            },{
                .type = core::Type::MEAT,
                .path = "recolte/Gigot.glb",
                .scale = .10f, .zOffset = .095f
            },{
                .type = core::Type::MAGIC_WATER,
                .path = "recolte/Fiole.glb",
                .scale = .10f, .zOffset = .095f
            }
        }};

        struct CreatureFile {
            std::string_view aiModel;
            std::size_t level;
            std::string_view path;
            float size;
        };

        constexpr std::array<CreatureFile, 16> creatureFiles{{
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

        std::string_view FindFamily(const std::string_view aiModel) {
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
    }

    std::expected<AssetLibrary, AssetError> AssetLibrary::load(const std::function<void()> &loaded) {
        AssetLibrary library;
        library.loadGlow();
        return library.loadResources(loaded)
                .and_then([&] { return library.loadHarvest(loaded); })
                .and_then([&] { return library.loadCreatures(loaded); })
                .and_then([&] { return library.loadMysteryBoxes(loaded); })
                .transform([&] {
                    library.loadIcons();
                    loaded();
                    return std::move(library);
                });
    }

    void AssetLibrary::loadGlow() {
        Image glow = GenImageGradientRadial(64, 64, 0.0f, WHITE, BLANK);
        m_glow = OwnedTexture{LoadTextureFromImage(glow)};
        UnloadImage(glow);
        SetTextureFilter(m_glow.get(), TEXTURE_FILTER_BILINEAR);
    }

    std::expected<void, AssetError> AssetLibrary::loadResources(const std::function<void()> &loaded) {
        for (const auto &model: resourceFiles) {
            auto resource = LoadModelRender(model.path).transform([&](const ModelRender &render) {
                ResourceModel newResource{
                    .resource = OwnedModel{render},
                    .scale = model.scale,
                    .zOffset = model.zOffset
                };
                const Vector2 range = PoseHeightRange(newResource.resource->model);
                newResource.minY = range.x;
                newResource.height = range.y - range.x;
                return newResource;
            });
            if (!resource) {
                return std::unexpected(std::move(resource).error());
            }
            m_resources.emplace(std::to_underlying(model.type), std::move(*resource));
            loaded();
        }
        return {};
    }

    std::expected<void, AssetError> AssetLibrary::loadHarvest(const std::function<void()> &loaded) {
        constexpr std::array<std::string_view, static_cast<std::size_t>(HarvestProp::Count)> props{
            "Pommier_1", "Pommier_2", "Pommier_3", "Source", "Broche", "Table", "Rondin", "Pierre"
        };
        for (std::size_t i = 0; i < props.size(); ++i) {
            try {
                m_harvest[i] = OwnedProp{loadModel(std::format("recolte/{}.glb", props[i]), {"Fire", "Eau"})};
            } catch (const std::runtime_error &error) {
                return std::unexpected(AssetError{error.what()});
            }
            loaded();
        }

        m_ground = OwnedTexture{LoadTexture(assetPath("sol.jpg").c_str())};
        loaded();
        return {};
    }

    std::expected<void, AssetError> AssetLibrary::loadCreatures(const std::function<void()> &loaded) {
        auto agent = LoadModelRender("Alien.gltf");
        if (!agent) {
            return std::unexpected(std::move(agent).error());
        }
        m_agent = OwnedModel{*agent};
        loaded();

        for (const auto &[aiModel, level, file, size]: creatureFiles) {
            auto body = LoadModelRender(file, size, true);
            if (!body) {
                return std::unexpected(std::move(body).error());
            }
            m_creatures.push_back({aiModel, level, OwnedModel{*body}});
            loaded();
        }
        return {};
    }

    std::expected<void, AssetError> AssetLibrary::loadMysteryBoxes(const std::function<void()> &loaded) {
        for (const std::string_view rarity: {"Commune", "Rare", "Legendaire"}) {
            auto box = LoadMysteryBox(rarity);
            if (!box) {
                return std::unexpected(std::move(box).error());
            }
            m_mysteryBoxes.push_back(std::move(*box));
            loaded();
        }
        return {};
    }

    void AssetLibrary::loadIcons() {
        const std::pair<core::Type, const char *> inventoryIcons[] = {
            {core::Type::MEAT, "meat.png"},
            {core::Type::CAKE, "cake.png"},
            {core::Type::APPLE, "fruit.png"},
            {core::Type::MAGIC_WATER, "magic_water.png"}
        };
        for (const auto &[type, filename]: inventoryIcons) {
            const auto iconPath = assetPath(std::format("icons/{}", filename));
            const auto texture = LoadTexture(iconPath.c_str());
            if (IsTextureValid(texture)) {
                SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
                m_inventoryIcons.emplace(std::to_underlying(type), OwnedTexture{texture});
            }
        }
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
