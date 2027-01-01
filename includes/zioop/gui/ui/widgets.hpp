#pragma once

#include <raylib.h>

#include "zioop/gui/ui/typography.hpp"
#include "zioop/gui/ui/theme.hpp"

import std;

namespace gui::ui {

    void DrawPanel(Rectangle rectangle, float radius, Color fill, Color outline = Outline);

    [[nodiscard]] float MeasureKeyHint(const Typography &typography, const std::string &key, const std::string &label);

    float DrawKeyHint(const Typography &typography, const std::string &key, const std::string &label, Vector2 position);

    void DrawAgentBadge(const Typography &typography, std::size_t id, Color color, Vector2 center, float radius, int size);

    [[nodiscard]] Rectangle ThoughtBounds(Vector2 badge, float reach, bool right);

    void DrawThought(Vector2 badge, float reach, bool right, float opacity, float time);

    void DrawHalo(Rectangle bounds);

    void DrawCentered(const Typography &typography, const std::string &text, Vector2 top, int size, Color color, Weight weight);

    [[nodiscard]] std::string Age(std::int64_t milliseconds);

}