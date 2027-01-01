#pragma once

#include <raylib.h>

import std;

namespace gui::world {
    [[nodiscard]] Shader loadWaterShader(std::string_view fragment);

    [[nodiscard]] Texture2D loadPuff();

    [[nodiscard]] Color mistColor(float night, float alpha);
}
