#pragma once

#include <raylib.h>

import std;


namespace gui::audio {
    struct SoundSource {
        enum class Kind : std::size_t { Cascade, Fountain, Brook, Campfire, Torch, Count };

        Kind kind{};
        Vector3 position{};
    };
}
