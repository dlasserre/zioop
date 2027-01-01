#include "zioop/gui/ui/history/history_bar.hpp"

#include "zioop/gui/ui/history/action_icon.hpp"
#include "zioop/gui/ui/history/action_tooltip.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;

namespace gui::ui {
    namespace {
        constexpr float LEFT_MARGIN = 66.0f;
        constexpr float RIGHT_MARGIN = 62.0f;
        constexpr float LINE_FROM_BOTTOM = 66.0f;
        constexpr float PIXELS_PER_SECOND = 38.0f;
        constexpr float MIN_WIDTH = 46.0f;
        constexpr float MAX_WIDTH = 130.0f;

        bool groupable(const scene::ActionType type) {
            return type == scene::ActionType::Move || type == scene::ActionType::Look || type == scene::ActionType::Inventory;
        }
    }

    void HistoryBar::update(const scene::AgentHistory &history, const float rightEdge, const Vector2 mouse) {
        const float bottom = static_cast<float>(GetScreenHeight());
        m_visible = history.available() && rightEdge > LEFT_MARGIN + RIGHT_MARGIN + MAX_WIDTH && bottom > 260.0f;
        m_hovered.reset();
        if (!m_visible) {
            m_agent.reset();
            m_actions.clear();
            m_groups.clear();
            m_frozen = false;
            return;
        }

        m_bounds = {0.0f, bottom - 120.0f, rightEdge, 120.0f};
        const bool sameAgent = m_agent == history.agent();
        const bool freeze = contains(mouse) && sameAgent;
        m_now = history.serverNow();
        if (!freeze || !m_frozen) {
            if (!sameAgent || m_actions.size() != history.actions().size() ||
                (!m_actions.empty() && m_actions.back().id != history.lastId())) {
                m_actions = history.actions();
            }
            m_agent = history.agent();
            m_frozenAt = m_now;
        }
        m_frozen = freeze;
        layout();

        if (!contains(mouse)) {
            return;
        }
        for (std::size_t i = 0; i < m_groups.size(); ++i) {
            if (mouse.x >= m_groups[i].x && mouse.x < m_groups[i].x + m_groups[i].width) {
                m_hovered = i;
            }
        }
    }

    void HistoryBar::layout() {
        m_groups.clear();
        float right = m_bounds.x + m_bounds.width - RIGHT_MARGIN;
        std::int64_t end = m_frozenAt;

        for (std::size_t next = m_actions.size(); next > 0;) {
            const std::size_t last = next - 1;
            std::size_t first = last;
            while (first > 0 && groupable(m_actions[last].type) &&
                   m_actions[first - 1].type == m_actions[last].type &&
                   m_actions[first - 1].success == m_actions[last].success) {
                --first;
            }

            const float seconds = static_cast<float>(end - m_actions[first].at) / 1000.0f;
            const float width = std::clamp(seconds * PIXELS_PER_SECOND, MIN_WIDTH, MAX_WIDTH);
            if (right - width < m_bounds.x + LEFT_MARGIN) {
                break;
            }
            right -= width;
            m_groups.push_back({.first = first, .last = last, .x = right, .width = width});
            end = m_actions[first].at;
            next = first;
        }
    }

    bool HistoryBar::contains(const Vector2 point) const {
        return m_visible && CheckCollisionPointRec(point, m_bounds);
    }

    std::span<const scene::ActionView> HistoryBar::hoveredPath() const {
        if (!m_hovered) {
            return {};
        }
        return std::span{m_actions}.first(m_groups[*m_hovered].last + 1);
    }

    void HistoryBar::draw(const render::FrameView &view, const Typography &type, const ModelRoster &roster) const {
        if (!m_visible || !m_agent) {
            return;
        }

        const float bottom = m_bounds.y + m_bounds.height;
        const float line = bottom - LINE_FROM_BOTTOM;
        DrawRectangleGradientV(0, static_cast<int>(bottom) - 170, GetScreenWidth(), 170,
                               Color{13, 16, 24, 0}, Color{13, 16, 24, 210});

        if (const auto agent = view.snapshot.agents.find(*m_agent); agent != view.snapshot.agents.end()) {
            DrawAgentBadge(type, *m_agent, roster.color(agent->second.model), {34.0f, line}, 14.0f, 15);
        }

        const float live = m_bounds.x + m_bounds.width - RIGHT_MARGIN + 4.0f;
        const Color liveColor = m_frozen ? TextSecondary : Gold;
        DrawLineEx({live, line - 32.0f}, {live, line + 28.0f}, 2.0f, liveColor);
        type.drawShadowed(m_frozen ? "paused" : "live", {live + 6.0f, line - 36.0f}, 13, liveColor, Weight::SemiBold);

        if (m_groups.empty()) {
            type.drawShadowed("No action yet", {LEFT_MARGIN, line - 9.0f}, 14, TimeText, Weight::Medium);
            return;
        }

        float lastLabel = std::numeric_limits<float>::max();
        for (const auto &group: m_groups) {
            drawGroup(view, type, roster, group);
            if (lastLabel - group.center() >= 90.0f) {
                DrawCentered(type, Age(m_now - m_actions[group.last].at), {group.center(), line + 24.0f}, 13, TimeText,
                             Weight::Medium);
                lastLabel = group.center();
            }
        }
        if (m_hovered) {
            const auto &group = m_groups[*m_hovered];
            const auto &action = m_actions[group.last];
            DrawActionTooltip(type, {action, group.count(), m_now - action.at}, {group.center(), line});
        }
    }

    void HistoryBar::drawGroup(const render::FrameView &view, const Typography &type, const ModelRoster &roster,
                               const Group &group) const {
        const auto &action = m_actions[group.last];
        const float line = m_bounds.y + m_bounds.height - LINE_FROM_BOTTOM;
        const Vector2 center{group.center(), line};

        DrawRectangleRounded({group.x + 1.5f, line - 4.0f, group.width - 3.0f, 8.0f}, 1.0f, 6,
                             Fade(ActionColor(action.type), action.success ? 1.0f : 0.45f));
        DrawActionIcon(action, center, m_hovered && &m_groups[*m_hovered] == &group);

        if (group.count() > 1) {
            DrawCentered(type, std::format("×{}", group.count()), {center.x, line - 41.0f}, 14, TextPrimary,
                         Weight::Medium);
            return;
        }

        const Texture2D icon = action.resource ? view.assets.inventoryIcon(*action.resource) : Texture2D{};
        const bool both = icon.id != 0 && action.targetId;
        const float above = line - 33.0f;
        if (icon.id != 0) {
            constexpr float size = 22.0f;
            const float scale = size / static_cast<float>(std::max(icon.width, icon.height));
            DrawTextureEx(icon, {center.x - size / 2 - (both ? 11.0f : 0.0f), above - size / 2}, 0.0f, scale, WHITE);
        }
        if (action.targetId) {
            const auto target = view.snapshot.agents.find(*action.targetId);
            const Color color = target == view.snapshot.agents.end() ? TextSecondary
                                                                     : roster.color(target->second.model);
            DrawAgentBadge(type, *action.targetId, color, {center.x + (both ? 11.0f : 0.0f), above}, 8.5f, 11);
        }
    }
}
