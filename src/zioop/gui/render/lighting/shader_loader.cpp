#include "zioop/gui/render/lighting/shader_loader.hpp"

#include "zioop/gui/assets/model_loader.hpp"

import std;

namespace gui::render {
    namespace {
        std::string shaderPath(const char *name) {
            return (std::filesystem::path(GetApplicationDirectory()) / "assets" / "shaders" / name).string();
        }
    }

    Shader loadLitShader() {
        const std::string fragment = "#version 330\n" + assets::readText("shaders/marks.glsl") + assets::readText("shaders/lit.fs");
        const Shader shader = LoadShaderFromMemory(assets::readText("shaders/lit.vs").c_str(), fragment.c_str());
        if (GetShaderLocation(shader, "markCount") < 0) {
            throw std::runtime_error("Unable to load shader lit.fs");
        }
        return shader;
    }

    Shader loadShaderFiles(const char *vertex, const char *fragment) {
        const auto vertexPath = vertex ? shaderPath(vertex) : std::string{};
        const auto fragmentPath = shaderPath(fragment);
        const Shader shader = LoadShader(vertex ? vertexPath.c_str() : nullptr, fragmentPath.c_str());
        if (!IsShaderValid(shader)) {
            throw std::runtime_error("Unable to load shader " + fragmentPath);
        }
        return shader;
    }

    void setVector(const Shader shader, const int location, const Vector3 value) {
        SetShaderValue(shader, location, &value, SHADER_UNIFORM_VEC3);
    }

    void setFloat(const Shader shader, const int location, const float value) {
        SetShaderValue(shader, location, &value, SHADER_UNIFORM_FLOAT);
    }
}
