#pragma once

#include <raylib.h>

import std;

namespace gui::render {
    [[nodiscard]] Shader LoadLitShader();

    [[nodiscard]] Shader LoadShaderFiles(const char *vertex, const char *fragment);

    void SetVector(Shader shader, int location, Vector3 value);

    void SetFloat(Shader shader, int location, float value);
}
