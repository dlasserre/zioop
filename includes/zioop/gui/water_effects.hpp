#pragma once

#include <raylib.h>

import std;

namespace gui {
    [[nodiscard]] Shader loadWaterShader(std::string_view fragment);

    [[nodiscard]] Texture2D loadPuff();

    [[nodiscard]] Color mistColor(float night, float alpha);
}
