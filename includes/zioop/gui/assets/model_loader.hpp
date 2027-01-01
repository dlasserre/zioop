#pragma once

#include <raylib.h>

import std;


namespace gui::assets {
    struct LoadedModel {
        Model model{};
        Model far{};
        std::vector<float> emissive;
        BoundingBox bounds{};
        ModelAnimation *animations{nullptr};
        int animationCount{0};

        [[nodiscard]] const Model &at(const float distance) const {
            constexpr float farDistance = 6.0f;
            return far.meshCount > 0 && distance > farDistance ? far : model;
        }
    };

    void unloadModel(LoadedModel &loaded);

    [[nodiscard]] std::string assetPath(std::string_view relative);

    [[nodiscard]] std::string readText(std::string_view relative);

    void correctMaterialColors(Model &model);

    void smoothTextures(const Model &model);

    [[nodiscard]] LoadedModel loadModel(
        std::string_view relative,
        std::initializer_list<std::string_view> emissiveMaterials = {}
    );
}
