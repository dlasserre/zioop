#pragma once

#include <raylib.h>

import std;

// What the pond and the fountain have in common.
namespace gui {
    // Loads a fragment shader of the water, with the lights of "pond_light.glsl". Throws when it does not compile.
    [[nodiscard]] Shader loadWaterShader(std::string_view fragment);

    // A soft white disc, for the mist and the drops.
    [[nodiscard]] Texture2D loadPuff();

    // Lit by the sky only, so that the mist never shines at night. "night" goes from 0 to 1.
    [[nodiscard]] Color mistColor(float night, float alpha);
}
