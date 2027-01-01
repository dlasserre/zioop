#pragma once

#include <raylib.h>

#include "zioop/gui/assets/model_sockets.hpp"
#include "zioop/gui/assets/owned.hpp"

import std;

namespace gui::assets {
    struct AssetError {
        std::string message;
    };

    struct ModelRender {
        Model model{};
        ModelAnimation *animations{};
        int animationCount{};
        float scale{0.1f};
        float baseY{0.0f};
        float height{0.4f};
        bool modelReady{false};
        bool detailed{false};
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

    [[nodiscard]] Vector2 poseHeightRange(const Model &model);

    [[nodiscard]] int findAnimation(const ModelRender &mesh, std::string_view name, std::string_view fallback = {});

    [[nodiscard]] std::expected<ModelRender, AssetError> loadModelRender(
        std::string_view name, float targetSize = 0.45f, bool detailed = false);

    void unloadModelRender(const ModelRender &model);

    using OwnedModel = Owned<ModelRender, &unloadModelRender>;
}
