#include "zioop/gui/assets/mystery_box_model.hpp"

import std;

namespace gui::assets {
    std::expected<MysteryBoxModel, AssetError> loadMysteryBox(const std::string_view rarity) {
        auto body = loadModelRender(std::format("mystery/MysteryBox_{}.glb", rarity), 1.0f, true);
        if (!body) {
            return std::unexpected(std::move(body).error());
        }
        body->height /= body->scale;
        body->scale = 1.0f;
        body->baseY = 0.0f;

        MysteryBoxModel box;
        constexpr std::array<std::string_view, 6> clips{"Spawn", "Idle", "Open", "Open_Idle", "Give", "Despawn"};
        for (std::size_t i = 0; i < clips.size(); ++i) {
            box.clips[i] = findAnimation(*body, clips[i]);
        }
        box.core = findBone(body->model, "box_core");
        box.gift = findBone(body->model, "box_gift");
        box.body = OwnedModel{*body};
        if (box.core < 0 || box.gift < 0 || std::ranges::contains(box.clips, -1)) {
            return std::unexpected(AssetError{std::format("Incomplete mystery box: {}", rarity)});
        }
        return box;
    }
}
