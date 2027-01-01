#include "zioop/gui/ui/agent/speech_callout.hpp"

#include <raymath.h>

import std;

namespace gui::ui {
    Callout MakeCallout(Vector2 badge, const Speech &speech, CalloutPlace place) {
        const float side = place.right ? 1.0f : -1.0f;
        const Vector2 elbow{badge.x + side * (18.0f + std::abs(place.rise - 34.0f) * 0.2f), badge.y - place.rise};
        const float x = place.right ? elbow.x + 2.0f : elbow.x - 2.0f - speech.width;
        return {
            badge, elbow, {elbow.x + side * (speech.width + 6.0f), elbow.y},
            {x, elbow.y - 4.0f - speech.height(), speech.width, speech.height()}, place.right
        };
    }

    Rectangle CalloutBounds(const Callout &callout) {
        const auto &text = callout.text;
        return {text.x - 10, text.y - 4, text.width + 20, text.height + 12};
    }

    float HiddenCost(const Callout &callout, Rectangle screen, std::span<const Rectangle> taken) {
        const Rectangle box = CalloutBounds(callout);
        const auto area = [](Rectangle r) { return r.width * r.height; };
        float hidden = 4.0f * (area(box) - area(GetCollisionRec(box, screen)));
        for (const auto &other: taken) {
            const float common = area(GetCollisionRec(box, other));
            if (common > 0) hidden += 500.0f + 2.0f * common;
            for (const float t: {0.5f, 0.75f, 1.0f})
                if (CheckCollisionPointRec(Vector2Lerp(callout.badge, callout.elbow, t), other)) hidden += 400.0f;
        }
        return hidden;
    }

    void DrawPointer(const Callout &callout, Color color) {
        const Vector2 out = Vector2Normalize(Vector2Subtract(callout.elbow, callout.badge));
        const Vector2 start = Vector2Add(callout.badge, Vector2Scale(out, 10.0f));
        for (const auto &[thickness, tint]: {std::pair{3.4f, Color{0, 0, 0, 136}}, std::pair{1.7f, color}}) {
            DrawLineEx(start, callout.elbow, thickness, tint);
            DrawLineEx(callout.elbow, callout.end, thickness, tint);
        }
    }
}
