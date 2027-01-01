#include "zioop/gui/ui/widgets.hpp"

#include <rlgl.h>

import std;

namespace gui::ui {
    void drawPanel(const Rectangle rectangle, const float radius, const Color fill, const Color outline) {
        const float shortest = std::max(1.0f, std::min(rectangle.width, rectangle.height));
        const float roundness = std::min(1.0f, radius * 2.0f / shortest);

        const Rectangle shadow{rectangle.x - 1.0f, rectangle.y + 2.0f, rectangle.width + 2.0f, rectangle.height + 3.0f};
        DrawRectangleRounded(shadow, roundness, 16, Color{0, 0, 0, 70});
        DrawRectangleRounded(rectangle, roundness, 16, fill);
        DrawRectangleRoundedLinesEx(rectangle, roundness, 16, 1.0f, outline);
    }

    float measureKeyHint(const Typography &typography, const std::string &key, const std::string &label) {
        return std::max(typography.measure(key, 12, Weight::SemiBold).x + 12.0f, 22.0f) + 6.0f
               + typography.measure(label, 13).x + 14.0f;
    }

    float drawKeyHint(const Typography &typography, const std::string &key, const std::string &label,
                      const Vector2 position) {
        constexpr int keySize = 12;
        constexpr int labelSize = 13;
        const Vector2 keyText = typography.measure(key, keySize, Weight::SemiBold);
        const Rectangle chip{
            .x = position.x, .y = position.y, .width = std::max(keyText.x + 12.0f, 22.0f), .height = 20.0f
        };

        DrawRectangleRounded(chip, 0.4f, 8, ui::SurfaceRaised);
        DrawRectangleRoundedLinesEx(chip, 0.4f, 8, 1.0f, Color{255, 255, 255, 50});
        typography.draw(
            key,
            {.x = chip.x + (chip.width - keyText.x) / 2.0f, .y = chip.y + (chip.height - keyText.y) / 2.0f},
            keySize,
            TextPrimary,
            Weight::SemiBold
        );

        const Vector2 labelText = typography.measure(label, labelSize);
        typography.draw(
            label,
            {chip.x + chip.width + 6.0f, chip.y + (chip.height - labelText.y) / 2.0f},
            labelSize,
            TextSecondary
        );

        return chip.width + 6.0f + labelText.x + 14.0f;
    }

    void drawAgentBadge(const Typography &type, const std::size_t id, const Color color, const Vector2 center,
                        const float radius, const int size) {
        const auto label = std::to_string(id);
        const auto measured = type.measure(label, size, Weight::SemiBold);
        const float fitted = std::max(radius, measured.x * 0.5f + 3.0f);
        DrawCircleV(center, fitted + 1.5f, WHITE);
        DrawCircleV(center, fitted, color);
        type.drawShadowed(label, {center.x - measured.x / 2, center.y - measured.y / 2}, size, WHITE,
                          Weight::SemiBold);
    }

    Rectangle thoughtBounds(const Vector2 badge, const float reach, const bool right) {
        constexpr float width = 32.0f, height = 18.0f;
        return {right ? badge.x + reach + 5.0f : badge.x - reach - 5.0f - width, badge.y - 13.0f, width, height};
    }

    void drawThought(const Vector2 badge, const float reach, const bool right, const float opacity, const float time) {
        const Rectangle bubble = thoughtBounds(badge, reach, right);
        const Color edge = Fade(Color{16, 20, 28, 255}, 0.6f * opacity);
        const Color fill = Fade(TextPrimary, opacity);
        const Vector2 trail{badge.x + (right ? 1.0f : -1.0f) * (reach + 2.5f), badge.y + 3.5f};
        DrawCircleV(trail, 3.5f, edge);
        DrawRectangleRounded({bubble.x - 1.5f, bubble.y - 1.5f, bubble.width + 3.0f, bubble.height + 3.5f}, 1.0f, 12, edge);
        DrawCircleV(trail, 2.2f, fill);
        DrawRectangleRounded(bubble, 1.0f, 12, fill);
        for (int dot = 0; dot < 3; ++dot) {
            const float phase = std::fmod(time * 1.3f + 1.0f - 0.18f * static_cast<float>(dot), 1.0f);
            const float jump = phase < 0.45f ? std::sin(phase / 0.45f * PI) : 0.0f;
            const Vector2 place{bubble.x + 8.0f + 8.0f * static_cast<float>(dot), bubble.y + 10.0f - 3.0f * jump};
            DrawCircleV(place, 2.6f, Fade(Color{30, 36, 48, 255}, opacity * (0.45f + 0.55f * jump)));
        }
    }

    void drawHalo(const Rectangle bounds) {
        rlPushMatrix();
        rlTranslatef(bounds.x + bounds.width / 2, bounds.y + bounds.height / 2, 0.0f);
        rlScalef(bounds.width / bounds.height, 1.0f, 1.0f);
        DrawCircleGradient(0, 0, bounds.height / 2, Color{13, 16, 24, 176}, Color{13, 16, 24, 0});
        rlPopMatrix();
    }

    void drawCentered(const Typography &type, const std::string &text, const Vector2 top, const int size,
                      const Color color, const Weight weight) {
        type.drawShadowed(text, {top.x - type.measure(text, size, weight).x / 2, top.y}, size, color, weight);
    }

    std::string formatAge(const std::int64_t milliseconds) {
        const auto seconds = std::max<std::int64_t>(milliseconds, 0) / 1000;
        return seconds < 60 ? std::format("{} s", seconds) : std::format("{} min", seconds / 60);
    }
}
