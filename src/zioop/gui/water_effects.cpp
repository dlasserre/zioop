#include "zioop/gui/water_effects.hpp"

#include <raymath.h>

#include "zioop/gui/assets.hpp"

import std;

namespace gui {
    namespace {
        std::string readShader(const std::string_view name) {
            const auto path = assetPath(std::format("shaders/{}", name));
            std::ifstream file(path);
            if (!file) {
                throw std::runtime_error("Missing shader " + path);
            }
            return {std::istreambuf_iterator<char>(file), {}};
        }
    }

    Shader loadWaterShader(const std::string_view fragment) {
        const std::string shared = "#version 330\n" + readShader("pond_light.glsl");
        const Shader shader = LoadShaderFromMemory(readShader("pond.vs").c_str(), (shared + readShader(fragment)).c_str());
        // When the compilation fails, raylib gives back its default shader, which knows nothing about time.
        if (!IsShaderValid(shader) || GetShaderLocation(shader, "time") < 0) {
            throw std::runtime_error(std::format("Unable to load the shader {}", fragment));
        }
        return shader;
    }

    Texture2D loadPuff() {
        const Image image = GenImageGradientRadial(64, 64, 0.0f, WHITE, Color{255, 255, 255, 0});
        const Texture2D puff = LoadTextureFromImage(image);
        UnloadImage(image);
        SetTextureFilter(puff, TEXTURE_FILTER_BILINEAR);
        return puff;
    }

    Color mistColor(const float night, const float alpha) {
        const auto between = [&](const float day, const float dark) { return static_cast<unsigned char>(Lerp(day, dark, night)); };
        return ColorAlpha({between(232.0f, 46.0f), between(242.0f, 58.0f), between(248.0f, 84.0f), 255}, alpha);
    }
}
