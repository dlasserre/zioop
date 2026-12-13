#include "zioop/gui/render/resource_renderer.hpp"

#include "zioop/gui/render/placement.hpp"

import std;


namespace gui::render {
    void DrawResources(const FrameView &view) {
        for (const auto &resource: view.snapshot.resources) {
            const auto *found = view.assets.resource(resource.type);
            if (found != nullptr) {
                const auto &model = *found;
                auto position = resource.position;

                const int cellX = static_cast<int>(std::lround(position.x * 4.0f));
                const int cellZ = static_cast<int>(std::lround(position.z * 4.0f));
                const auto seed = 100u + static_cast<unsigned>(resource.type);

                position.x += (hash01(cellX, cellZ, seed) - 0.5f) * 0.24f;
                position.z += (hash01(cellX, cellZ, seed + 1) - 0.5f) * 0.24f;
                const float angle = hash01(cellX, cellZ, seed + 2) * 360.0f;
                const float scale = model.scale * (0.85f + 0.3f * hash01(cellX, cellZ, seed + 3));
                position.y = view.terrain.heightAt(position.x, position.z) - model.minY * scale;

                view.lighting.drawModel(model.resource->model, PlacementTransform(position, angle, scale));
            }
        }
    }
}
