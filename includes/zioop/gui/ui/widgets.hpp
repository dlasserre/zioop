#pragma once

#include <raylib.h>

#include "zioop/gui/ui/typography.hpp"
#include "zioop/gui/ui/theme.hpp"

import std;

namespace gui::ui {

    void drawPanel(Rectangle rectangle, float radius, Color fill, Color outline = Outline);

    [[nodiscard]] float measureKeyHint(const Typography &typography, const std::string &key, const std::string &label);

    float drawKeyHint(const Typography &typography, const std::string &key, const std::string &label, Vector2 position);

    void drawAgentBadge(const Typography &typography, std::size_t id, Color color, Vector2 center, float radius, int size);

    [[nodiscard]] Rectangle thoughtBounds(Vector2 badge, float reach, bool right);

    void drawThought(Vector2 badge, float reach, bool right, float opacity, float time);

    void drawHalo(Rectangle bounds);

    void drawCentered(const Typography &typography, const std::string &text, Vector2 top, int size, Color color, Weight weight);

    [[nodiscard]] std::string formatAge(std::int64_t milliseconds);

}