#include "zioop/gui/render/mystery/mystery_boxes.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/mystery/box_pose.hpp"
#include "zioop/gui/render/mystery/box_timing.hpp"
#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/render/placement.hpp"

import std;

namespace gui::render {
    void drawMysteryBoxes(const FrameView &view) {
        for (const auto &box: view.scene.boxes()) {
            const auto &[color, pale, rays, sparks, force] = styleOf(box);
            const Matrix world = boxTransform(view, box);
            setBoxPose(view, box);
            const float flash = fadingFlash(sinceBurst(box), 4.0f);
            const float shake = box.clip == BoxClip::Open ? wave(box.age, 0.1f, 0.7f, 0.8f, 1.0f) : 0.0f;
            const float ember = 0.55f + 0.15f * std::sin(view.elapsed * 2.4f + box.cell.x) + 0.8f * opened(box) + 1.2f * flash + 0.9f * shake;
            view.creatures.draw(view.lighting, view.assets.mysteryBox(box.rarity).body.get(), world,
                                colorVector(color, (0.9f * flash + 0.35f * shake) * force), ember);

            for (std::size_t i = 0; i < box.gifts.size(); ++i) {
                const float age = box.giftAge(i);
                const float size = giftSize(age);
                const auto *item = view.assets.resource(box.gifts[i]);
                if (size <= 0.0f || !item) {
                    continue;
                }
                const float scale = 0.16f / std::max(item->height, 0.01f) * size;
                const Matrix centered = MatrixTranslate(0.0f, -item->minY - item->height * 0.5f, 0.0f);
                view.lighting.drawModel(item->resource.get().model,
                                        MatrixMultiply(centered, placementTransform(giftPlace(view, box, world, i, age),
                                                                                    age * 260.0f, scale)), WHITE);
            }
        }
    }
}
