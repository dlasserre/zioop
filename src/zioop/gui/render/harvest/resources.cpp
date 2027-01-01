#include "zioop/gui/render/harvest/resources.hpp"

#include <raymath.h>

#include "zioop/gui/render/harvest/harvest_furniture.hpp"
#include "zioop/gui/render/harvest/harvest_items.hpp"
#include "zioop/gui/render/harvest/harvest_place.hpp"

import std;

namespace gui::render {
    void DrawResources(const FrameView &view, const float night) {
        const bool shadows = view.lighting.pass() == Lighting::Pass::Shadow;
        if (!shadows) {
            view.water.prepare(view.lighting, view.elapsed);
        }
        ForEachHarvestPlace(view, [&](const HarvestPlace &place) {
            if (!view.lighting.sees(Vector3Add(place.base, {0.0f, 0.25f, 0.0f}), 0.65f)) {
                return;
            }
            if (place.spot.kind >= 0) {
                DrawHarvestFurniture(view, place, night);
            }
            if (shadows && Vector3Distance(place.base, view.camera.position) > 7.0f) {
                return;
            }
            for (int type = 0; type < static_cast<int>(scene::HarvestSpot::Types); ++type) {
                DrawHarvestItems(view, place, type);
            }
        });
    }
}
