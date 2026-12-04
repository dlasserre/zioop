#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/lighting.hpp"
#include "zioop/gui/terrain.hpp"
#include "zioop/gui/assets/asset_library.hpp"
#include "zioop/gui/scene/scene_state.hpp"

import std;


namespace gui {
    struct FrameView {
        const Camera3D &camera;
        const MatrixSnapshot &snapshot;
        const scene::SceneState &scene;
        const assets::AssetLibrary &assets;
        const Terrain &terrain;
        const Lighting &lighting;
        float elapsed;
    };
}
