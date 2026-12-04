#pragma once

#include <raylib.h>

#include "zioop/gui/assets/owned.hpp"

import std;


namespace gui::assets {
    struct ModelRender {
        Model model{};
        ModelAnimation *animations{};
        int animationCount{};
        float scale{0.1f};
        float baseY{0.0f};
        float height{0.4f};
        bool modelReady{false};
        int walkAnimation{-1};
        int idleAnimation{-1};
        int attackAnimation{-1};
        int hitAnimation{-1};
        int takeAnimation{-1};
        int ritualAnimation{-1};
        int levelUpAnimation{-1};
        int deathAnimation{-1};
    };

    void UnloadModelRender(const ModelRender &model);

    using OwnedModel = Owned<ModelRender, &UnloadModelRender>;

    struct ResourceModel {
        OwnedModel resource;
        float scale{0.3f};
        float zOffset{.095f};
        float minY{0.0f};
    };

    struct AssetError {
        std::string message;
    };

    class AssetLibrary {
    public:
        [[nodiscard]] static std::expected<AssetLibrary, AssetError> load();

        AssetLibrary(AssetLibrary &&) = default;

        AssetLibrary &operator=(AssetLibrary &&) = default;

        AssetLibrary(const AssetLibrary &) = delete;

        AssetLibrary &operator=(const AssetLibrary &) = delete;

        ~AssetLibrary() = default;

        [[nodiscard]] const ModelRender &agent() const {
            return m_agent.get();
        }

        [[nodiscard]] const ResourceModel *resource(int type) const;

        [[nodiscard]] Texture2D inventoryIcon(int type) const;

        [[nodiscard]] Texture2D ground() const {
            return m_ground.get();
        }

        [[nodiscard]] Texture2D glow() const {
            return m_glow.get();
        }

    private:
        AssetLibrary() = default;

        OwnedTexture m_glow;
        std::unordered_map<int, ResourceModel> m_resources;
        OwnedTexture m_ground;
        OwnedModel m_agent;
        std::unordered_map<int, OwnedTexture> m_inventoryIcons;
    };
}
