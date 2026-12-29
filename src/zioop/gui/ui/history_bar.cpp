#include "zioop/gui/ui/history_bar.hpp"

#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;
import zioop.core.types;


namespace gui::ui {
    namespace {
        constexpr float ICON_RADIUS = 17.0f;
        constexpr float LEFT_MARGIN = 66.0f;
        constexpr float RIGHT_MARGIN = 62.0f;
        constexpr float LINE_FROM_BOTTOM = 66.0f;
        constexpr float PIXELS_PER_SECOND = 38.0f;
        constexpr float MIN_WIDTH = 46.0f;
        constexpr float MAX_WIDTH = 130.0f;
        constexpr Color Failure{232, 55, 44, 255};
        constexpr Color FailureText{255, 157, 149, 255};

        bool Groupable(const ActionType type) {
            return type == ActionType::Move || type == ActionType::Look || type == ActionType::Inventory;
        }

        // Pictograms, drawn as lines in a 20 x 20 box centred on the icon.
        std::vector<std::vector<Vector2> > Glyph(const ActionType type) {
            switch (type) {
                case ActionType::Move:
                    return {{{-7, 0}, {6, 0}}, {{1, -5}, {6, 0}, {1, 5}}};
                case ActionType::Take:
                    return {{{0, -8}, {0, 3}}, {{-5, -2}, {0, 3}, {5, -2}}, {{-7, 8}, {7, 8}}};
                case ActionType::Give:
                    return {{{0, 5}, {0, -7}}, {{-5, -2}, {0, -7}, {5, -2}}, {{-7, 8}, {7, 8}}};
                case ActionType::Drop:
                    return {{{-4, -8}, {4, -8}, {4, 0}, {-4, 0}, {-4, -8}}, {{-7, 7}, {-2, 7}}, {{2, 7}, {7, 7}}};
                case ActionType::Attack:
                    return {{{-7, 7}, {6, -6}}, {{1, -6}, {6, -6}, {6, -1}}, {{-6, 1}, {-1, 6}}};
                case ActionType::Broadcast:
                    return {{{-8, -6}, {8, -6}, {8, 4}, {-1, 4}, {-5, 8}, {-5, 4}, {-8, 4}, {-8, -6}}};
                case ActionType::Look:
                    return {
                        {{-9, 0}, {-4.5f, -3.9f}, {0, -5}, {4.5f, -3.9f}, {9, 0},
                         {4.5f, 3.9f}, {0, 5}, {-4.5f, 3.9f}, {-9, 0}},
                        {{-1.5f, 0}, {1.5f, 0}}, {{0, -1.5f}, {0, 1.5f}}
                    };
                case ActionType::Heal:
                    return {{{0, -7}, {0, 7}}, {{-7, 0}, {7, 0}}};
                case ActionType::Ritual:
                    return {{{0, -9}, {2.5f, -3}, {9, -2.5f}, {4, 2}, {5.5f, 8}, {0, 5},
                             {-5.5f, 8}, {-4, 2}, {-9, -2.5f}, {-2.5f, -3}, {0, -9}}};
                case ActionType::Invocation:
                    return {{{0, -9}, {2, -2}, {9, 0}, {2, 2}, {0, 9}, {-2, 2}, {-9, 0}, {-2, -2}, {0, -9}}};
                case ActionType::Inventory:
                    return {{{-7, -3}, {7, -3}, {6, 8}, {-6, 8}, {-7, -3}}, {{-3, -3}, {-3, -8}, {3, -8}, {3, -3}}};
                case ActionType::Unknown:
                    break;
            }
            return {{{-5, 0}, {5, 0}}};
        }

        void DrawStroke(const std::vector<Vector2> &points, const Vector2 center, const float scale) {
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

        void DrawActionIcon(const ActionView &action, const Vector2 center, const bool hovered) {
            const float radius = hovered ? ICON_RADIUS + 3.0f : ICON_RADIUS;
            const Color color = ActionColor(action.type);
            if (action.success) {
                DrawCircleV(center, radius + 2.0f, hovered ? Gold : WHITE);
                DrawCircleV(center, radius, color);
            } else {
                DrawCircleV(center, radius, Fade(color, 0.6f));
                for (int i = 0; i < 12; ++i) {
                    const float start = static_cast<float>(i) * 30.0f;
                    DrawRing(center, radius - 0.5f, radius + 1.5f, start, start + 18.0f, 6, hovered ? Gold : Failure);
                }
            }

            for (const auto &stroke: Glyph(action.type)) {
                DrawStroke(stroke, center, radius / 15.0f);
            }

            if (!action.success) {
                const Vector2 cross{center.x + radius * 0.75f, center.y - radius * 0.75f};
                DrawCircleV(cross, 7.0f, Failure);
                DrawLineEx({cross.x - 3, cross.y - 3}, {cross.x + 3, cross.y + 3}, 2.0f, WHITE);
                DrawLineEx({cross.x + 3, cross.y - 3}, {cross.x - 3, cross.y + 3}, 2.0f, WHITE);
            }
        }

        void DrawCentered(const Typography &type, const std::string &text, const Vector2 top, const int size,
                          const Color color, const Weight weight) {
            type.drawShadowed(text, {top.x - type.measure(text, size, weight).x / 2, top.y}, size, color, weight);
        }

        std::string ResourceWithArticle(const std::optional<int> resource) {
            if (resource) {
                switch (static_cast<core::Type>(*resource)) {
                    case core::Type::APPLE: return "une pomme";
                    case core::Type::CAKE: return "un gâteau";
                    case core::Type::MEAT: return "de la viande";
                    case core::Type::MAGIC_WATER: return "de l'eau magique";
                    default: break;
                }
            }
            return "un objet";
        }

        std::string Towards(const std::optional<int> direction) {
            if (direction) {
                switch (static_cast<core::Direction>(*direction)) {
                    case core::Direction::NORTH: return " vers le nord";
                    case core::Direction::SOUTH: return " vers le sud";
                    case core::Direction::EAST: return " vers l'est";
                    case core::Direction::WEST: return " vers l'ouest";
                }
            }
            return {};
        }

        std::string Describe(const ActionView &action, const std::size_t count) {
            const auto times = count > 1 ? std::format(" {} fois", count) : std::string{};
            switch (action.type) {
                case ActionType::Move:
                    return count > 1 ? std::format("Avance de {} cases", count)
                                     : "Avance d'une case" + Towards(action.direction);
                case ActionType::Look:
                    return "Regarde" + (count > 1 ? times : Towards(action.direction));
                case ActionType::Inventory:
                    return "Consulte son sac" + times;
                case ActionType::Take:
                    return "Ramasse " + ResourceWithArticle(action.resource);
                case ActionType::Drop:
                    return "Pose " + ResourceWithArticle(action.resource);
                case ActionType::Give:
                    return "Donne " + ResourceWithArticle(action.resource) +
                           (action.targetId ? std::format(" au monstre {}", *action.targetId) : "");
                case ActionType::Attack:
                    return action.targetId ? std::format("Attaque le monstre {}", *action.targetId) : "Attaque";
                case ActionType::Broadcast:
                    return "Parle";
                case ActionType::Heal:
                    return "Se soigne";
                case ActionType::Ritual:
                    return "Fait un rituel";
                case ActionType::Invocation:
                    return "Invoque un monstre";
                case ActionType::Unknown:
                    break;
            }
            return action.name;
        }
    }

    Color ActionColor(const ActionType type) {
        switch (type) {
            case ActionType::Move: return {91, 107, 134, 255};
            case ActionType::Look: return {47, 143, 155, 255};
            case ActionType::Take: return {63, 157, 90, 255};
            case ActionType::Drop: return {168, 112, 66, 255};
            case ActionType::Attack: return {200, 66, 59, 255};
            case ActionType::Broadcast: return {74, 134, 216, 255};
            case ActionType::Inventory: return {122, 106, 88, 255};
            case ActionType::Ritual: return {131, 83, 201, 255};
            case ActionType::Invocation: return {78, 70, 190, 255};
            case ActionType::Give: return {217, 154, 30, 255};
            case ActionType::Heal: return {214, 90, 148, 255};
            case ActionType::Unknown: break;
        }
        return TextSecondary;
    }

    void HistoryBar::update(const AgentHistory &history, const float rightEdge, const Vector2 mouse) {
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
            while (first > 0 && Groupable(m_actions[last].type) &&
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

    std::span<const ActionView> HistoryBar::hoveredPath() const {
        if (!m_hovered) {
            return {};
        }
        return std::span{m_actions}.first(m_groups[*m_hovered].last + 1);
    }

    void HistoryBar::draw(const FrameView &view, const Typography &type, const ModelRoster &roster) const {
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
        type.drawShadowed(m_frozen ? "pause" : "direct", {live + 6.0f, line - 36.0f}, 13, liveColor, Weight::SemiBold);

        if (m_groups.empty()) {
            type.drawShadowed("Aucune action pour l'instant", {LEFT_MARGIN, line - 9.0f}, 14, TimeText, Weight::Medium);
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
            drawTooltip(type, m_groups[*m_hovered]);
        }
    }

    void HistoryBar::drawGroup(const FrameView &view, const Typography &type, const ModelRoster &roster,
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

        // What was used, and on whom, side by side above the icon.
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

    void HistoryBar::drawTooltip(const Typography &type, const Group &group) const {
        const auto &action = m_actions[group.last];
        const auto title = Describe(action, group.count()) + (action.success ? "" : " : raté");
        const auto place = std::format("case ({}, {})  ·  il y a {}", action.x, action.y, Age(m_now - action.at));
        const bool spoken = action.type == ActionType::Broadcast && action.success;
        const auto message = action.message.empty()
                                 ? std::string{}
                                 : type.fit(spoken ? "« " + action.message + " »" : action.message, 13, 360.0f,
                                            Weight::Medium);

        const float width = std::max({
                                type.measure(title, 15, Weight::SemiBold).x,
                                type.measure(place, 12, Weight::Medium).x,
                                message.empty() ? 0.0f : type.measure(message, 13, Weight::Medium).x
                            }) + 28.0f;
        const float height = message.empty() ? 46.0f : 65.0f;
        const float line = m_bounds.y + m_bounds.height - LINE_FROM_BOTTOM;
        const float maxX = std::max(8.0f, static_cast<float>(GetScreenWidth()) - width - 8.0f);
        const Rectangle box{
            std::clamp(group.center() - width / 2, 8.0f, maxX), line - 62.0f - height, width, height
        };
        const float middle = box.x + box.width / 2;

        DrawLineEx({group.center(), box.y + box.height}, {group.center(), line - 48.0f}, 1.5f, WHITE);
        DrawRectangleRounded({box.x - 1.5f, box.y - 1.5f, box.width + 3.0f, box.height + 3.0f}, 0.3f, 8,
                             action.success ? ActionColor(action.type) : Failure);
        DrawRectangleRounded(box, 0.3f, 8, Color{20, 18, 28, 255});
        DrawCentered(type, title, {middle, box.y + 5.0f}, 15, TextPrimary, Weight::SemiBold);
        if (!message.empty()) {
            DrawCentered(type, message, {middle, box.y + 25.0f}, 13, action.success ? TextPrimary : FailureText,
                         Weight::Medium);
        }
        DrawCentered(type, place, {middle, box.y + box.height - 20.0f}, 12, TimeText, Weight::Medium);
    }
}
