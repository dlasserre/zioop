#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    [[nodiscard]] Shader loadLitShader();

    [[nodiscard]] Shader loadShaderFiles(const char *vertex, const char *fragment);

    void setVector(Shader shader, int location, Vector3 value);

    void setFloat(Shader shader, int location, float value);
}
