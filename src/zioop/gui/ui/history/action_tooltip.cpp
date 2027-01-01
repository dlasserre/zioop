#include "zioop/gui/ui/history/action_tooltip.hpp"

#include "zioop/gui/ui/history/action_icon.hpp"
#include "zioop/gui/ui/history/action_text.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;

namespace gui::ui {
    namespace {
        constexpr Color FailureText{255, 157, 149, 255};
    }

    void drawActionTooltip(const Typography &type, const ActionTooltip &tooltip, const Vector2 anchor) {
        const auto &[action, count, age] = tooltip;
        const auto title = describeAction(action, count) + (action.success ? "" : ": failed");
        const auto place = std::format("cell ({}, {})  ·  {} ago", action.x, action.y, formatAge(age));
        const bool spoken = action.type == scene::ActionType::Broadcast && action.success;
        const auto message = action.message.empty()
                                 ? std::string{}
                                 : type.fit(spoken ? "\"" + action.message + "\"" : action.message, 13, 360.0f,
                                            Weight::Medium);

        const float width = std::max({
                                type.measure(title, 15, Weight::SemiBold).x,
                                type.measure(place, 12, Weight::Medium).x,
                                message.empty() ? 0.0f : type.measure(message, 13, Weight::Medium).x
                            }) + 28.0f;
        const float height = message.empty() ? 46.0f : 65.0f;
        const float maxX = std::max(8.0f, static_cast<float>(GetScreenWidth()) - width - 8.0f);
        const Rectangle box{
            std::clamp(anchor.x - width / 2, 8.0f, maxX), anchor.y - 62.0f - height, width, height
        };
        const float middle = box.x + box.width / 2;

        DrawLineEx({anchor.x, box.y + box.height}, {anchor.x, anchor.y - 48.0f}, 1.5f, WHITE);
        DrawRectangleRounded({box.x - 1.5f, box.y - 1.5f, box.width + 3.0f, box.height + 3.0f}, 0.3f, 8,
                             action.success ? actionColor(action.type) : Failure);
        DrawRectangleRounded(box, 0.3f, 8, Color{20, 18, 28, 255});
        drawCentered(type, title, {middle, box.y + 5.0f}, 15, TextPrimary, Weight::SemiBold);
        if (!message.empty()) {
            drawCentered(type, message, {middle, box.y + 25.0f}, 13, action.success ? TextPrimary : FailureText,
                         Weight::Medium);
        }
        drawCentered(type, place, {middle, box.y + box.height - 20.0f}, 12, TimeText, Weight::Medium);
    }
}
