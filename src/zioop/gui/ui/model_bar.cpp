#include "zioop/gui/ui/model_bar.hpp"

#include "zioop/gui/render/palette.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;


namespace gui::ui {
    void ModelRoster::record(const scene::MatrixSnapshot &snapshot) {
        for (auto &entry: m_entries) {
            entry.count = 0;
        }

        for (const auto &agent: snapshot.agents | std::views::values) {
            auto entry = std::ranges::find(m_entries, agent.model, &ModelEntry::name);
            if (entry == m_entries.end()) {
                const auto color = agent.model.empty() ? TextSecondary : render::ModelColor(m_nextColor++);
                entry = m_entries.insert(m_entries.end(), {.name = agent.model, .color = color});
            }
            ++entry->count;
        }
    }

    Color ModelRoster::color(const std::string &model) const {
        const auto entry = std::ranges::find(m_entries, model, &ModelEntry::name);
        return entry == m_entries.end() ? TextSecondary : entry->color;
    }

    static auto ActiveModels(const ModelRoster &roster) {
        return roster.entries() | std::views::filter([](const ModelEntry &entry) { return entry.count > 0; });
    }

    std::string ModelSummary(const std::string &clock, const ModelRoster &roster) {
        const auto count = std::ranges::distance(ActiveModels(roster));
        return std::format("{}   ·   {} modèle{}", clock, count, count > 1 ? "s" : "");
    }

    Rectangle ModelHeaderBounds(const Typography &type, const std::string &summary) {
        return {10, 8, type.measure(summary, 16, Weight::Medium).x + 30.0f, 30};
    }

    Rectangle ModelListBounds(const ModelRoster &roster) {
        return {12, 39, 242, static_cast<float>(std::ranges::distance(ActiveModels(roster))) * 21.0f};
    }

    void DrawModelBar(const Typography &type, const ModelRoster &roster, const std::string &summary, bool expanded) {
        const auto header = ModelHeaderBounds(type, summary);
        type.drawShadowed(summary, {16, 14}, 16, TextPrimary, Weight::Medium);
        const float x = header.x + header.width - 11.0f;
        const float y = expanded ? 25.0f : 20.0f;
        const float dy = expanded ? -4.0f : 4.0f;
        DrawLineEx({x - 4, y}, {x, y + dy}, 1.5f, TextPrimary);
        DrawLineEx({x, y + dy}, {x + 4, y}, 1.5f, TextPrimary);
        if (!expanded) return;

        float row = ModelListBounds(roster).y;
        for (const auto &entry : ActiveModels(roster)) {
            DrawCircleV({20, row + 8}, 4.0f, entry.color);
            const auto name = type.fit(entry.name.empty() ? "Inconnu" : entry.name, 14, 177, Weight::Medium);
            type.drawShadowed(name, {31, row}, 14, TextPrimary, Weight::Medium);
            type.drawShadowed(std::format("×{}", entry.count), {213, row}, 14, TextPrimary, Weight::Medium);
            row += 21.0f;
        }
    }
}
