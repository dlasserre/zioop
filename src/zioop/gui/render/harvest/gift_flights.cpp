#include "zioop/gui/render/harvest/gift_flights.hpp"

#include <raymath.h>

import std;

namespace gui::render {
    void DrawGiftFlights(const FrameView &view) {
        for (const auto &gift: view.scene.gifts()) {
            const Texture2D icon = view.assets.inventoryIcon(gift.resource);
            if (!icon.id) {
                continue;
            }

            const auto &receiver = view.scene.motions().at(gift.targetId);
            const auto &target = receiver.current;
            const float t = gift.age / scene::GiftFlight::Duration;
            auto position = Vector3Lerp(gift.from, target, t);
            position.y = view.terrain.heightAt(position.x, position.z) + receiver.body->height
                         + 0.08f + 0.45f * (4.0f * t * (1.0f - t));
            const float opacity = std::clamp((1.0f - t) * 5.0f, 0.0f, 1.0f);
            DrawBillboard(view.camera, icon, position, 0.22f, Fade(WHITE, opacity));
        }
    }
}
