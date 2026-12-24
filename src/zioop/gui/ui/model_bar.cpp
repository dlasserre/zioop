#include "zioop/gui/ui/model_bar.hpp"

#include "zioop/gui/palette.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;


namespace gui::ui {
    void ModelRoster::record(const MatrixSnapshot &snapshot) {
        for (auto &entry: m_entries) {
            entry.count = 0;
        }

        for (const auto &agent: snapshot.agents | std::views::values) {
            auto entry = std::ranges::find(m_entries, agent.model, &ModelEntry::name);
            if (entry == m_entries.end()) {
                const auto color = agent.model.empty() ? TextSecondary : ModelColor(m_nextColor++);
                entry = m_entries.insert(m_entries.end(), {.name = agent.model, .color = color});
            }
            ++entry->count;
        }
    }

    Color ModelRoster::color(const std::string &model) const {
        const auto entry = std::ranges::find(m_entries, model, &ModelEntry::name);
        return entry == m_entries.end() ? TextSecondary : entry->color;
    }

    void DrawModelBar(const Typography &typography, const ModelRoster &roster, const float maxWidth) {
        constexpr int textSize = 13;
        constexpr float left = 12.0f;
        constexpr float top = 98.0f;
        constexpr float height = 30.0f;
        constexpr float padding = 10.0f;
        constexpr float dotRadius = 5.0f;
        constexpr float gap = 8.0f;
        constexpr float maxNameWidth = 200.0f;

        Vector2 position{left, top};

        for (const auto &entry: roster.entries()) {
            if (entry.count == 0) {
                continue;
            }

            const auto name = typography.fit(entry.name.empty() ? "Inconnu" : entry.name, textSize, maxNameWidth,
                                             Weight::Medium);
            const auto count = std::format("{}", entry.count);
            const Vector2 nameSize = typography.measure(name, textSize, Weight::Medium);
            const Vector2 countSize = typography.measure(count, textSize, Weight::SemiBold);
            const float width = padding * 2.0f + dotRadius * 2.0f + gap * 2.0f + nameSize.x + countSize.x;

            if (position.x > left && position.x + width > left + maxWidth) {
                position = {left, position.y + height + gap};
            }

            const Rectangle chip{position.x, position.y, width, height};
            DrawPanel(chip, 10.0f, Surface, Fade(entry.color, 0.55f));

            const float centerY = chip.y + height / 2.0f;
            float x = chip.x + padding;
            DrawCircleV({x + dotRadius, centerY}, dotRadius, entry.color);
            x += dotRadius * 2.0f + gap;
            typography.draw(name, {x, centerY - nameSize.y / 2.0f}, textSize, TextPrimary, Weight::Medium);
            x += nameSize.x + gap;
            typography.draw(count, {x, centerY - countSize.y / 2.0f}, textSize, entry.color, Weight::SemiBold);

            position.x += width + gap;
        }
    }
}
