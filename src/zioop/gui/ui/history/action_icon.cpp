#include "zioop/gui/ui/history/action_icon.hpp"

#include "zioop/gui/ui/theme.hpp"

import std;

namespace gui::ui {
    namespace {
        constexpr float ICON_RADIUS = 17.0f;

        std::vector<std::vector<Vector2> > glyph(const scene::ActionType type) {
            switch (type) {
                case scene::ActionType::Move:
                    return {{{-7, 0}, {6, 0}}, {{1, -5}, {6, 0}, {1, 5}}};
                case scene::ActionType::Take:
                    return {{{0, -8}, {0, 3}}, {{-5, -2}, {0, 3}, {5, -2}}, {{-7, 8}, {7, 8}}};
                case scene::ActionType::Give:
                    return {{{0, 5}, {0, -7}}, {{-5, -2}, {0, -7}, {5, -2}}, {{-7, 8}, {7, 8}}};
                case scene::ActionType::Drop:
                    return {{{-4, -8}, {4, -8}, {4, 0}, {-4, 0}, {-4, -8}}, {{-7, 7}, {-2, 7}}, {{2, 7}, {7, 7}}};
                case scene::ActionType::Attack:
                    return {{{-7, 7}, {6, -6}}, {{1, -6}, {6, -6}, {6, -1}}, {{-6, 1}, {-1, 6}}};
                case scene::ActionType::Broadcast:
                    return {{{-8, -6}, {8, -6}, {8, 4}, {-1, 4}, {-5, 8}, {-5, 4}, {-8, 4}, {-8, -6}}};
                case scene::ActionType::Look:
                    return {
                        {{-9, 0}, {-4.5f, -3.9f}, {0, -5}, {4.5f, -3.9f}, {9, 0},
                         {4.5f, 3.9f}, {0, 5}, {-4.5f, 3.9f}, {-9, 0}},
                        {{-1.5f, 0}, {1.5f, 0}}, {{0, -1.5f}, {0, 1.5f}}
                    };
                case scene::ActionType::Heal:
                    return {{{0, -7}, {0, 7}}, {{-7, 0}, {7, 0}}};
                case scene::ActionType::Ritual:
                    return {{{0, -9}, {2.5f, -3}, {9, -2.5f}, {4, 2}, {5.5f, 8}, {0, 5},
                             {-5.5f, 8}, {-4, 2}, {-9, -2.5f}, {-2.5f, -3}, {0, -9}}};
                case scene::ActionType::Invocation:
                    return {{{0, -9}, {2, -2}, {9, 0}, {2, 2}, {0, 9}, {-2, 2}, {-9, 0}, {-2, -2}, {0, -9}}};
                case scene::ActionType::Inventory:
                    return {{{-7, -3}, {7, -3}, {6, 8}, {-6, 8}, {-7, -3}}, {{-3, -3}, {-3, -8}, {3, -8}, {3, -3}}};
                case scene::ActionType::Unknown:
                    break;
            }
            return {{{-5, 0}, {5, 0}}};
        }

        void drawStroke(const std::vector<Vector2> &points, const Vector2 center, const float scale) {
            constexpr float thickness = 2.4f;
            const auto place = [&](const Vector2 p) {
                return Vector2{center.x + p.x * scale, center.y + p.y * scale};
            };
            for (std::size_t i = 0; i < points.size(); ++i) {
                DrawCircleV(place(points[i]), thickness * 0.5f, WHITE);
                if (i > 0) {
                    DrawLineEx(place(points[i - 1]), place(points[i]), thickness, WHITE);
                }
            }
        }
    }

    Color ActionColor(const scene::ActionType type) {
        switch (type) {
            case scene::ActionType::Move: return {91, 107, 134, 255};
            case scene::ActionType::Look: return {47, 143, 155, 255};
            case scene::ActionType::Take: return {63, 157, 90, 255};
            case scene::ActionType::Drop: return {168, 112, 66, 255};
            case scene::ActionType::Attack: return {200, 66, 59, 255};
            case scene::ActionType::Broadcast: return {74, 134, 216, 255};
            case scene::ActionType::Inventory: return {122, 106, 88, 255};
            case scene::ActionType::Ritual: return {131, 83, 201, 255};
            case scene::ActionType::Invocation: return {78, 70, 190, 255};
            case scene::ActionType::Give: return {217, 154, 30, 255};
            case scene::ActionType::Heal: return {214, 90, 148, 255};
            case scene::ActionType::Unknown: break;
        }
        return TextSecondary;
    }

    void DrawActionIcon(const scene::ActionView &action, const Vector2 center, const bool hovered) {
        const float radius = hovered ? ICON_RADIUS + 3.0f : ICON_RADIUS;
        const Color color = ActionColor(action.type);
        if (action.success) {
            DrawCircleV(center, radius + 2.0f, hovered ? Gold : WHITE);
            DrawCircleV(center, radius, color);
        } else {
            DrawCircleV(center, radius, Fade(color, 0.6f));
            for (int i = 0; i < 12; ++i) {
                const float start = static_cast<float>(i) * 30.0f;
                DrawRing(center, radius - 0.5f, radius + 1.5f, start, start + 18.0f, 6, hovered ? Gold : FAILURE);
            }
        }

        for (const auto &stroke: glyph(action.type)) {
            drawStroke(stroke, center, radius / 15.0f);
        }

        if (!action.success) {
            const Vector2 cross{center.x + radius * 0.75f, center.y - radius * 0.75f};
            DrawCircleV(cross, 7.0f, FAILURE);
            DrawLineEx({cross.x - 3, cross.y - 3}, {cross.x + 3, cross.y + 3}, 2.0f, WHITE);
            DrawLineEx({cross.x + 3, cross.y - 3}, {cross.x - 3, cross.y + 3}, 2.0f, WHITE);
        }
    }
}
