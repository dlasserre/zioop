#pragma once

#include <raylib.h>

#include "zioop/gui/typography.hpp"
#include "zioop/gui/ui/theme.hpp"

import std;

namespace gui::ui {

    void DrawPanel(Rectangle rectangle, float radius, Color fill, Color outline = Outline);

    [[nodiscard]] float MeasureKeyHint(const Typography &typography, const std::string &key, const std::string &label);

    float DrawKeyHint(const Typography &typography, const std::string &key, const std::string &label, Vector2 position);

    // Round badge with the number of a monster, in the colour of its model.
    void DrawAgentBadge(const Typography &typography, std::size_t id, Color color, Vector2 center, float radius, int size);

    // Place of the thought bubble of a monster, on one side of its badge. `reach` is the radius of that badge.
    [[nodiscard]] Rectangle ThoughtBounds(Vector2 badge, float reach, bool right);

    // Small bubble with three dots that jump one after the other.
    void DrawThought(Vector2 badge, float reach, bool right, float opacity, float time);

    // Soft dark stain that keeps a text readable on the scene.
    void DrawHalo(Rectangle bounds);

    // "41 s", "2 min"
    [[nodiscard]] std::string Age(std::int64_t milliseconds);

}