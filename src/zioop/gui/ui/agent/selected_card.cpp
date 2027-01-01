#include "zioop/gui/ui/agent/selected_card.hpp"

#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;
import zioop.core.types;

namespace gui::ui {
    namespace {
        constexpr float CARD_HEIGHT = 88.0f;

        void DrawStar(Vector2 center) {
            for (int i = 0; i < 10; ++i) {
                const auto point = [center](int index) {
                    const float angle = (static_cast<float>(index) * 36.0f - 90.0f) * DEG2RAD;
                    const float radius = index % 2 == 0 ? 6.5f : 3.0f;
                    return Vector2{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
                };
                DrawTriangle(center, point(i + 1), point(i), Gold);
            }
        }

        const char *ResourceName(int type) {
            switch (static_cast<core::Type>(type)) {
                case core::Type::APPLE: return "Apple";
                case core::Type::MEAT: return "Meat";
                case core::Type::CAKE: return "Cake";
                case core::Type::MAGIC_WATER: return "Water";
                default: return "?";
            }
        }

        void DrawTether(const AgentMarker &mark, const CardPlace &card, const Speech &speech) {
            const auto [x, y, width, height] = card.bounds;
            const bool speaking = !speech.lines.empty();
            const Vector2 end{card.onRight ? x : x + std::min(width, 120.0f), card.above ? y + height : y};
            const float bend = speaking && card.above ? x + width + 14.0f : end.x + 14.0f;
            const Vector2 elbow{card.onRight ? end.x - 14.0f : bend, end.y};
            if (speaking) DrawHalo({x - 45, y + height - 26, speech.width + 90, speech.height() + 56});
            DrawLineEx(mark.head, elbow, 1.6f, Gold);
            DrawLineEx(elbow, end, 1.6f, Gold);
        }

        void DrawIdentity(const Typography &type, const SelectedAgent &selected, const Rectangle &bounds) {
            const auto &[id, agent, color, mark] = selected;
            const float x = bounds.x;
            const float y = bounds.y;
            const auto number = std::to_string(id);
            type.drawShadowed(number, {x, y}, 26, TextPrimary, Weight::SemiBold);
            const float starsX = x + type.measure(number, 26, Weight::SemiBold).x + 12;
            const auto stars = std::min<std::size_t>(agent.level, 5);
            for (std::size_t i = 0; i < stars; ++i) DrawStar({starsX + i * 15.0f, y + 13.0f});
            if (agent.level > stars)
                type.drawShadowed(std::format("×{}", agent.level), {starsX + 72, y + 5}, 13, Gold);
            DrawCircleV({x + 3, y + 35}, 3.2f, color);
            type.drawShadowed(type.fit(agent.model.empty() ? "Unknown" : agent.model, 13, bounds.width - 12, Weight::Medium),
                              {x + 11, y + 28}, 13, TextPrimary, Weight::Medium);
        }

        void DrawHealth(const Typography &type, const scene::AgentView &agent, const Rectangle &bar) {
            const float ratio = std::clamp(static_cast<float>(agent.health) / std::max(1, agent.maxHealth), 0.0f, 1.0f);
            DrawRectangleRounded({bar.x - 1, bar.y - 1, bar.width + 2, bar.height + 2}, 1, 8, TextPrimary);
            DrawRectangleRounded(bar, 1, 8, Color{51, 34, 65, 255});
            if (ratio > 0) DrawRectangleRounded({bar.x, bar.y, bar.width * ratio, bar.height}, 1, 8, render::HealthColor(ratio));
            const auto hp = std::to_string(agent.health);
            type.drawShadowed(hp, {bar.x + (bar.width - type.measure(hp, 12, Weight::SemiBold).x) / 2, bar.y - 1},
                              12, WHITE, Weight::SemiBold);
        }

        void DrawThinking(const render::FrameView &view, const Typography &type, const std::size_t id, const Rectangle &bar) {
            if (const auto motion = view.scene.motions().find(id);
                motion != view.scene.motions().end() && motion->second.thought > 0.0f) {
                type.drawShadowed("thinking…", {bar.x + bar.width + 10, bar.y - 1}, 13,
                                  Fade(TimeText, motion->second.thought), Weight::Medium);
            }
        }

        float DrawInventory(const render::FrameView &view, const Typography &type, const scene::AgentView &agent, const Rectangle &bounds) {
            const float x = bounds.x;
            float itemX = x;
            float itemY = bounds.y + 65;
            for (const auto &item: agent.inventory) {
                if (!item.quantity) continue;
                const Texture2D icon = view.assets.inventoryIcon(item.type);
                const std::string label = icon.id ? std::to_string(item.quantity)
                                                  : std::format("{} {}", ResourceName(item.type), item.quantity);
                const float advance = type.measure(label, 14, Weight::Medium).x + (icon.id ? 27.0f : 6.0f);
                if (itemX > x && itemX + advance > x + bounds.width) {
                    itemY += 20;
                    itemX = x;
                }
                if (icon.id) {
                    const float scale = 19.0f / std::max(icon.width, icon.height);
                    DrawTextureEx(icon, {itemX, itemY}, 0, scale, WHITE);
                }
                type.drawShadowed(label, {itemX + (icon.id ? 21.0f : 0.0f), itemY + 2}, 14, WHITE, Weight::Medium);
                itemX += advance;
            }
            return itemY;
        }
    }

    std::optional<CardPlace> PlaceCard(const AgentMarker &mark, float rightEdge) {
        const float width = std::min(195.0f, rightEdge - 12);
        if (width < 85) return {};
        const float maxX = std::max(6.0f, rightEdge - width);
        const bool onRight = mark.head.x + 68.0f + width <= rightEdge;
        const float x = std::clamp(mark.head.x + (onRight ? 68.0f : -68.0f - width), 6.0f, maxX);
        const float lift = std::clamp(GetScreenHeight() * 0.22f, 80.0f, 196.0f);
        const bool above = mark.head.y >= CARD_HEIGHT + 46;
        const float y = std::clamp(above ? mark.head.y - lift - CARD_HEIGHT : mark.head.y + 44.0f,
                                   8.0f, std::max(8.0f, GetScreenHeight() - CARD_HEIGHT - 8.0f));
        return CardPlace{{x, y, width, CARD_HEIGHT}, onRight, above};
    }

    void DrawSelectedCard(const render::FrameView &view, const Typography &type, const SelectedAgent &selected,
                          const CardPlace &card, const Speech &speech) {
        const Rectangle &bounds = card.bounds;
        const Rectangle bar{bounds.x, bounds.y + 46, std::min(bounds.width, 120.0f), 12};
        DrawTether(selected.mark, card, speech);
        DrawIdentity(type, selected, bounds);
        DrawHealth(type, selected.agent, bar);
        DrawThinking(view, type, selected.id, bar);
        const float itemY = DrawInventory(view, type, selected.agent, bounds);
        DrawSpeech(type, speech, {bounds.x, std::max(bounds.y + bounds.height + 2, itemY + 24)}, false);
    }
}
