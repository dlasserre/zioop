#pragma once

#include <raylib.h>

#include "zioop/gui/assets/model_loader.hpp"
#include "zioop/gui/assets/model_render.hpp"
#include "zioop/gui/assets/mystery_box_model.hpp"
#include "zioop/gui/assets/owned.hpp"

import std;


namespace gui::assets {
    struct ResourceModel {
        OwnedModel resource;
        float scale{0.3f};
        float zOffset{.095f};
        float minY{0.0f};
        float height{};
    };

    enum class HarvestProp : std::size_t { AppleTree1, AppleTree2, AppleTree3, Spring, Spit, Table, Log, Stone, Count };

    inline void unloadHarvestProp(LoadedModel prop) {
        unloadModel(prop);
    }

    using OwnedProp = Owned<LoadedModel, &unloadHarvestProp>;

    class AssetLibrary {
    public:
        [[nodiscard]] static std::expected<AssetLibrary, AssetError> load(const std::function<void()> &loaded);

        AssetLibrary(AssetLibrary &&) = default;

        AssetLibrary &operator=(AssetLibrary &&) = default;

        AssetLibrary(const AssetLibrary &) = delete;

        AssetLibrary &operator=(const AssetLibrary &) = delete;

        ~AssetLibrary() = default;

        [[nodiscard]] const ModelRender &agent(std::string_view aiModel, std::size_t level) const;

        [[nodiscard]] const ResourceModel *resource(int type) const;

        [[nodiscard]] const LoadedModel &harvest(const HarvestProp prop) const {
            return m_harvest[static_cast<std::size_t>(prop)].get();
        }

        [[nodiscard]] const MysteryBoxModel &mysteryBox(const std::size_t rarity) const {
            return m_mysteryBoxes.at(rarity);
        }

        [[nodiscard]] Texture2D inventoryIcon(int type) const;

        [[nodiscard]] Texture2D ground() const {
            return m_ground.get();
        }

        [[nodiscard]] Texture2D glow() const {
            return m_glow.get();
        }

    private:
        struct Creature {
            std::string_view aiModel;
            std::size_t level;
            OwnedModel body;
        };

        AssetLibrary() = default;

        void loadGlow();

        [[nodiscard]] std::expected<void, AssetError> loadResources(const std::function<void()> &loaded);

        [[nodiscard]] std::expected<void, AssetError> loadHarvest(const std::function<void()> &loaded);

        [[nodiscard]] std::expected<void, AssetError> loadCreatures(const std::function<void()> &loaded);

        [[nodiscard]] std::expected<void, AssetError> loadMysteryBoxes(const std::function<void()> &loaded);

        void loadIcons();

        OwnedTexture m_glow;
        std::unordered_map<int, ResourceModel> m_resources;
        std::array<OwnedProp, static_cast<std::size_t>(HarvestProp::Count)> m_harvest;
        OwnedTexture m_ground;
        OwnedModel m_agent;
        std::vector<Creature> m_creatures;
        std::vector<MysteryBoxModel> m_mysteryBoxes;
        std::unordered_map<int, OwnedTexture> m_inventoryIcons;
    };
}
