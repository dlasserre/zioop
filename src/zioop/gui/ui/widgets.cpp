#include "zioop/gui/ui/widgets.hpp"

import std;

namespace gui::ui {
    void DrawPanel(const Rectangle rectangle, const float radius, const Color fill, const Color outline) {
        const float shortest = std::max(1.0f, std::min(rectangle.width, rectangle.height));
        const float roundness = std::min(1.0f, radius * 2.0f / shortest);

        const Rectangle shadow{rectangle.x - 1.0f, rectangle.y + 2.0f, rectangle.width + 2.0f, rectangle.height + 3.0f};
        DrawRectangleRounded(shadow, roundness, 16, Color{0, 0, 0, 70});
        DrawRectangleRounded(rectangle, roundness, 16, fill);
        DrawRectangleRoundedLinesEx(rectangle, roundness, 16, 1.0f, outline);
    }

    float MeasureKeyHint(const Typography &typography, const std::string &key, const std::string &label) {
        return std::max(typography.measure(key, 12, Weight::SemiBold).x + 12.0f, 22.0f) + 6.0f
               + typography.measure(label, 13).x + 14.0f;
    }

    float DrawKeyHint(const Typography &typography, const std::string &key, const std::string &label,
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

    void DrawSpeechBubble(const Typography &typography, const std::string &message, const Vector2 tip,
                          const Color border) {
        constexpr int fontSize = 15;
        constexpr float padding = 10.0f;
        constexpr float tail = 9.0f;
        constexpr float maxTextWidth = 230.0f;
        constexpr float lineHeight = 21.0f;

        const auto lines = typography.wrap(message, fontSize, maxTextWidth, 3, Weight::Medium);
        float textWidth = 0.0f;
        for (const auto &line: lines) {
            textWidth = std::max(textWidth, typography.measure(line, fontSize, Weight::Medium).x);
        }

        const float width = textWidth + padding * 2.0f;
        const float height = static_cast<float>(lines.size()) * lineHeight + padding * 2.0f - 4.0f;
        const Rectangle bubble{
            .x = std::round(tip.x - width / 2.0f),
            .y = std::round(tip.y - tail - height),
            .width = width,
            .height = height
        };

        constexpr Color paper{250, 251, 253, 250};
        DrawPanel(bubble, 12.0f, paper, Fade(border, 0.9f));
        DrawTriangle(
            {.x = tip.x - tail, .y = bubble.y + height - 1.5f},
            {.x = tip.x, .y = tip.y},
            {.x = tip.x + tail, .y = bubble.y + height - 1.5f},
            paper
        );
        DrawLineEx(
            {.x = tip.x - tail, .y = bubble.y + height - 0.5f},
            {.x = tip.x, .y = tip.y}, 1.0f, Fade(border, 0.9f));
        DrawLineEx(
            {.x = tip.x + tail, .y = bubble.y + height - 0.5f},
            {.x = tip.x, .y = tip.y}, 1.0f, Fade(border, 0.9f));

        float y = bubble.y + padding - 2.0f;
        for (const auto &line: lines) {
            const float lineWidth = typography.measure(line, fontSize, Weight::Medium).x;
            typography.draw(line, {bubble.x + (bubble.width - lineWidth) / 2.0f, y}, fontSize,
                            Color{24, 28, 38, 255}, Weight::Medium);
            y += lineHeight;
        }
    }
}
