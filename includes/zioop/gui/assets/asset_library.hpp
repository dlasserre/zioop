#pragma once

#include <raylib.h>

#include "zioop/gui/assets.hpp"
#include "zioop/gui/assets/owned.hpp"

import std;


namespace gui::assets {
    // Bones without skin, named "fire_...", that show where a monster burns. Below 0, it has none.
    struct FireSockets {
        static constexpr std::size_t Crest = 11;
        static constexpr std::size_t Back = 4;

        std::array<int, Crest> crest{}; // The top, then left and right in turn, down to the cheeks.
        std::array<int, Back> back{};
        std::array<int, 2> nose{};
        int mouth{-1};
    };

    // The same for the lightning, with bones named "bolt_...".
    struct BoltSockets {
        static constexpr std::size_t Back = 4;

        std::array<int, Back> back{}; // Tips of the crystals, from the neck to the tail.
        std::array<int, 2> antenna{};
        int tail{-1};
        int mouth{-1};
    };

    // The same for the forge of the golem, with bones named "forge_...".
    struct ForgeSockets {
        std::array<int, 2> steam{}; // Tops of the chimneys.
        int heart{-1};
        int fist{-1};
        int mouth{-1};
    };

    // The same for the lights of the lantern, with bones named "lamp_...".
    struct LampSockets {
        std::vector<int> hands{}; // Lanterns it carries: none, one or two.
        std::vector<int> drops{}; // Pearls of light around the bell.
        int flame{-1};
        int tip{-1}; // Top of the flame.
        int mouth{-1};
    };

    struct ModelRender {
        Model model{};
        ModelAnimation *animations{};
        int animationCount{};
        float scale{0.1f};
        float baseY{0.0f};
        float height{0.4f};
        bool modelReady{false};
        bool detailed{false}; // Drawn by CreatureShader, which moves the skin on the graphics card.
        int walkAnimation{-1};
        int idleAnimation{-1};
        int attackAnimation{-1};
        int hitAnimation{-1};
        int takeAnimation{-1};
        int ritualAnimation{-1};
        int levelUpAnimation{-1};
        FireSockets fire{};
        BoltSockets bolt{};
        ForgeSockets forge{};
        LampSockets lamp{};
    };

    void UnloadModelRender(const ModelRender &model);

    using OwnedModel = Owned<ModelRender, &UnloadModelRender>;

    struct ResourceModel {
        OwnedModel resource;
        float scale{0.3f};
        float zOffset{.095f};
        float minY{0.0f};
        float height{};
    };

    // A box that floats above a cell. Drawn at its own size: one unit for one cell, the ground at 0.
    struct MysteryBoxModel {
        OwnedModel body;
        std::array<int, 6> clips{}; // Spawn, Idle, Open, Open_Idle, Give, Despawn.
        int core{-1};               // Bone in the crystal.
        int gift{-1};               // Bone that carries the gift to the monster.
    };

    // The spots that carry the resources, ten model units for one cell.
    enum class HarvestProp : std::size_t { AppleTree1, AppleTree2, AppleTree3, Spring, Spit, Table, Log, Stone, Count };

    inline void UnloadHarvestProp(LoadedModel prop) {
        unloadModel(prop);
    }

    using OwnedProp = Owned<LoadedModel, &UnloadHarvestProp>;

    struct AssetError {
        std::string message;
    };

    class AssetLibrary {
    public:
        // Calls "loaded" after each file.
        [[nodiscard]] static std::expected<AssetLibrary, AssetError> load(const std::function<void()> &loaded);

        AssetLibrary(AssetLibrary &&) = default;

        AssetLibrary &operator=(AssetLibrary &&) = default;

        AssetLibrary(const AssetLibrary &) = delete;

        AssetLibrary &operator=(const AssetLibrary &) = delete;

        ~AssetLibrary() = default;

        // The monster of this AI at this level, or the usual alien when it has none of its own.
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
            std::string_view aiModel; // Family of the AI: "claude", "gpt", "bot"...
            std::size_t level; // First level with this look.
            OwnedModel body;
        };

        AssetLibrary() = default;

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
