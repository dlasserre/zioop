#include "zioop/gui/ui/chat.hpp"

#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;


namespace gui::ui {
    namespace {
        constexpr std::size_t MAX_ENTRIES = 200;
        constexpr int TEXT_SIZE = 14;
        constexpr float LINE_HEIGHT = 20.0f;
        constexpr float TIME_HEIGHT = 17.0f;
        constexpr float GAP = 14.0f;
        constexpr float TEXT_WIDTH = 260.0f;
        constexpr float THREAD_FROM_RIGHT = 40.0f;
        constexpr float TEXT_FROM_RIGHT = 64.0f;
        constexpr float BOTTOM_MARGIN = 36.0f;
        constexpr float TOP_MARGIN = 24.0f;
        constexpr float FADE_HEIGHT = 50.0f;
        constexpr float SCROLL_STEP = 60.0f;
    }

    float ChatPanel::Entry::height() const {
        return static_cast<float>(lines.size()) * LINE_HEIGHT + TIME_HEIGHT;
    }

    float ChatPanel::contentHeight() const {
        float height = 0.0f;
        for (const auto &entry: m_entries) {
            height += entry.height() + GAP;
        }
        return height;
    }

    void ChatPanel::record(const MatrixSnapshot &previous, const MatrixSnapshot &next) {
        const auto messageOf = [](const MatrixSnapshot &snapshot, const std::size_t id) {
            const auto agent = snapshot.agents.find(id);
            return agent == snapshot.agents.end() ? std::string{} : agent->second.message;
        };

        for (auto &entry: m_entries) {
            entry.live = entry.live && messageOf(next, entry.agentId) == entry.message;
        }

        for (const auto &[id, agent]: next.agents) {
            if (agent.message.empty() || messageOf(previous, id) == agent.message) {
                continue;
            }
            m_entries.push_back({.agentId = id, .model = agent.model, .message = agent.message, .at = GetTime()});
            if (m_entries.size() > MAX_ENTRIES) {
                m_entries.pop_front();
            }
        }
    }

    bool ChatPanel::update(const Typography &type, const Vector2 mouse, const float wheel) {
        if (!m_visible) {
            return false;
        }

        for (auto &entry: m_entries) {
            if (!entry.lines.empty()) {
                continue;
            }
            entry.lines = type.wrap(entry.message, TEXT_SIZE, TEXT_WIDTH, entry.message.size(), Weight::Medium);
            if (entry.lines.empty()) {
                entry.lines.emplace_back("..."); // Only spaces were said.
            }
            if (m_offset > 0.0f) {
                m_offset += entry.height() + GAP; // The message being read does not move.
            }
        }

        const bool used = wheel != 0.0f && contains(mouse) && !IsCursorHidden();
        if (used) {
            m_offset += wheel * SCROLL_STEP;
        }
        const float room = static_cast<float>(GetScreenHeight()) - BOTTOM_MARGIN - TOP_MARGIN;
        m_offset = std::clamp(m_offset, 0.0f, std::max(0.0f, contentHeight() - GAP - room));
        return used;
    }

    bool ChatPanel::contains(const Vector2 point) const {
        const float top = static_cast<float>(GetScreenHeight()) - BOTTOM_MARGIN - contentHeight();
        return m_visible && point.x >= static_cast<float>(GetScreenWidth()) - ChatPanelWidth && point.y >= top;
    }

    void ChatPanel::draw(const Typography &type, const ModelRoster &roster) const {
        if (!m_visible) {
            return;
        }

        const float right = static_cast<float>(GetScreenWidth());
        const float screenBottom = static_cast<float>(GetScreenHeight());
        const float thread = right - THREAD_FROM_RIGHT;
        const float textRight = right - TEXT_FROM_RIGHT;

        constexpr Color shade{13, 16, 24, 210};
        DrawRectangleGradientH(static_cast<int>(right) - 430, 0, 320, static_cast<int>(screenBottom),
                               Fade(shade, 0.0f), shade);
        DrawRectangle(static_cast<int>(right) - 110, 0, 110, static_cast<int>(screenBottom), shade);

        const auto alignRight = [&](const std::string &text, const float y, const int size, const Color color) {
            type.drawShadowed(text, {textRight - type.measure(text, size, Weight::Medium).x, y}, size, color,
                              Weight::Medium);
        };

        if (m_entries.empty()) {
            alignRight("Aucun message pour l'instant", screenBottom - BOTTOM_MARGIN - LINE_HEIGHT, TEXT_SIZE, TimeText);
            return;
        }

        struct Placed {
            const Entry *entry;
            float top;
        };
        std::vector<Placed> placed;
        float bottom = screenBottom - BOTTOM_MARGIN + m_offset;
        for (const auto &entry: m_entries | std::views::reverse) {
            const float top = bottom - entry.height();
            if (bottom < 0.0f) {
                break;
            }
            if (top < screenBottom) {
                placed.push_back({&entry, top});
            }
            bottom = top - GAP;
        }
        if (placed.empty()) {
            return;
        }

        const float threadTop = std::max(0.0f, placed.back().top + placed.back().entry->height() / 2);
        const float threadBottom = screenBottom - BOTTOM_MARGIN + 10.0f;
        DrawLineEx({thread, threadTop}, {thread, threadBottom}, 3.4f, Color{0, 0, 0, 136});
        DrawLineEx({thread, threadTop}, {thread, threadBottom}, 1.7f, Gold);
        if (m_offset > 0.0f) { // Newer messages are below.
            DrawLineEx({thread - 6, threadBottom - 6}, {thread, threadBottom}, 2.0f, Gold);
            DrawLineEx({thread, threadBottom}, {thread + 6, threadBottom - 6}, 2.0f, Gold);
        }

        const double now = GetTime();
        for (const auto &[entry, top]: placed) {
            const auto fading = [&](const Color color, const float y) {
                return Fade(color, std::clamp(std::min(y / FADE_HEIGHT, (screenBottom - y - LINE_HEIGHT) / 14.0f),
                                              0.0f, 1.0f));
            };

            float y = top;
            for (const auto &line: entry->lines) {
                alignRight(line, y, TEXT_SIZE, fading(TextPrimary, y));
                y += LINE_HEIGHT;
            }
            const auto age = Age(static_cast<std::int64_t>((now - entry->at) * 1000.0));
            alignRight(entry->live ? "direct" : age, y, 12, fading(entry->live ? Gold : TimeText, y));

            DrawAgentBadge(type, entry->agentId, roster.color(entry->model), {thread, top + entry->height() / 2},
                           10.5f, 13);
        }
    }
}
