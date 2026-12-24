#include "zioop/gui/ui/chat.hpp"

#include "zioop/gui/palette.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;


namespace gui::ui {
    void ChatLog::record(const MatrixSnapshot &previous, const MatrixSnapshot &next) {
        constexpr std::size_t MaxEntries = 200;

        for (const auto &[id, agent]: next.agents) {
            if (agent.message.empty()) {
                continue;
            }
            const auto known = previous.agents.find(id);
            if (known != previous.agents.end() && known->second.message == agent.message) {
                continue;
            }

            const auto now = std::chrono::zoned_time{
                std::chrono::current_zone(),
                std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())
            };
            m_entries.push_back({
                .agentId = id,
                .x = agent.x,
                .y = agent.y,
                .time = std::format("{:%H:%M:%S}", now),
                .message = agent.message
            });
            if (m_entries.size() > MaxEntries) {
                m_entries.pop_front();
            }
        }
    }

    void DrawChatPanel(const Typography &typography, const ChatLog &chat) {
        const auto &entries = chat.entries();
        constexpr float width = ChatPanelWidth;
        constexpr float margin = 12.0f;
        constexpr float padding = 14.0f;
        constexpr int titleSize = 18;
        constexpr int headerSize = 12;
        constexpr int messageSize = 14;
        constexpr float lineHeight = 20.0f;
        constexpr float cardPadding = 10.0f;
        constexpr float cardGap = 8.0f;

        const Rectangle panel{
            static_cast<float>(GetScreenWidth()) - width - margin,
            margin,
            width,
            static_cast<float>(GetScreenHeight()) - margin * 2.0f
        };
        ui::DrawPanel(panel, 14.0f, Color{16, 20, 28, 200});

        typography.draw("Messages", {panel.x + padding, panel.y + padding}, titleSize, ui::TextPrimary, Weight::SemiBold);
        const auto count = std::format("{}", entries.size());
        const Vector2 countSize = typography.measure(count, 12, Weight::SemiBold);
        const float titleWidth = typography.measure("Messages", titleSize, Weight::SemiBold).x;
        const Rectangle badge{panel.x + padding + titleWidth + 8.0f, panel.y + padding + 3.0f,
                              std::max(countSize.x + 14.0f, 22.0f), 20.0f};
        DrawRectangleRounded(badge, 1.0f, 12, ui::SurfaceRaised);
        typography.draw(count, {badge.x + (badge.width - countSize.x) / 2.0f, badge.y + (badge.height - countSize.y) / 2.0f},
                          12, ui::TextSecondary, Weight::SemiBold);
        ui::DrawKeyHint(typography, "M", "Masquer", {panel.x + panel.width - padding - 80.0f, panel.y + padding + 3.0f});

        const float top = panel.y + padding + titleSize + 22.0f;
        DrawLineEx({panel.x + padding, top - 8.0f}, {panel.x + panel.width - padding, top - 8.0f}, 1.0f, ui::Outline);

        if (entries.empty()) {
            typography.draw("Aucun message pour l'instant", {panel.x + padding, top + 4.0f}, messageSize, ui::TextSecondary);
            return;
        }

        const float cardWidth = panel.width - padding * 2.0f;
        const float textWidth = cardWidth - cardPadding * 2.0f - 6.0f;
        float bottom = panel.y + panel.height - padding;

        for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
            const auto lines = typography.wrap(it->message, messageSize, textWidth, 3);
            const float cardHeight = cardPadding * 2.0f + 18.0f + static_cast<float>(lines.size()) * lineHeight;
            const float y = bottom - cardHeight;
            if (y < top) {
                break;
            }

            const auto color = AgentColor(it->agentId);
            const Rectangle card{panel.x + padding, y, cardWidth, cardHeight};
            DrawRectangleRounded(card, std::min(1.0f, 16.0f / cardHeight), 12, Color{255, 255, 255, 10});
            DrawRectangleRounded({card.x, card.y + 6.0f, 3.0f, card.height - 12.0f}, 1.0f, 4, color);

            const float textX = card.x + cardPadding + 6.0f;
            typography.draw(std::format("Agent #{}", it->agentId), {textX, y + cardPadding - 2.0f}, headerSize + 1,
                              ColorBrightness(color, 0.35f), Weight::SemiBold);
            const auto meta = std::format("({}, {})  {}", it->x, it->y, it->time);
            const float metaWidth = typography.measure(meta, headerSize).x;
            typography.draw(meta, {card.x + card.width - cardPadding - metaWidth, y + cardPadding - 1.0f}, headerSize,
                              ui::TextSecondary);

            float lineY = y + cardPadding + 18.0f;
            for (const auto &line: lines) {
                typography.draw(line, {textX, lineY}, messageSize, ui::TextPrimary);
                lineY += lineHeight;
            }

            bottom = y - cardGap;
        }
    }
}
