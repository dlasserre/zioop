#include "zioop/gui/ui/agent/agent_cards.hpp"

#include "zioop/gui/ui/agent/thought_bubbles.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;

namespace gui::ui {
    void AgentCards::draw(const render::FrameView &view, const Typography &type, const ModelRoster &roster, const float rightEdge) {
        const float screenHeight = static_cast<float>(GetScreenHeight());
        Layout layout{
            .screen = {8, 8, rightEdge - 16, screenHeight - (view.selected ? 128.0f : 16.0f)},
            .taken = {{0, 0, 250, 40}}
        };
        placeMarkers(view, layout);
        placeSelected(view, type, rightEdge, layout);
        placeSpeeches(view, type, roster, layout);
        drawOverlay(view, type, roster, layout);

        if (layout.card) {
            const auto id = *view.selected;
            const auto &agent = view.snapshot.agents.at(id);
            DrawSelectedCard(view, type, {id, agent, roster.color(agent.model), layout.marks.at(id)}, *layout.card,
                             layout.selectedSpeech);
        }
    }

    void AgentCards::placeMarkers(const render::FrameView &view, Layout &layout) {
        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto mark = ProjectAgent(view, id, agent);
            if (!mark) {
                continue;
            }
            layout.marks.emplace(id, *mark);
            const float top = id == view.selected ? mark->head.y : mark->badge.y - 12;
            layout.taken.push_back({mark->head.x - 12, top, 24, mark->body.y + 10 - top});
        }
    }

    void AgentCards::placeSelected(const render::FrameView &view, const Typography &type, const float rightEdge, Layout &layout) {
        if (!view.selected) {
            return;
        }
        const auto selected = layout.marks.find(*view.selected);
        if (selected == layout.marks.end()) {
            return;
        }
        layout.card = PlaceCard(selected->second, rightEdge);
        if (!layout.card) {
            return;
        }
        auto bounds = layout.card->bounds;
        const auto &message = view.snapshot.agents.at(selected->first).message;
        layout.selectedSpeech = WrapSpeech(type, message, std::min(165.0f, bounds.width));
        bounds.height += layout.selectedSpeech.height();
        layout.taken.push_back(bounds);
        layout.messages.push_back(bounds);
    }

    void AgentCards::placeSpeeches(const render::FrameView &view, const Typography &type, const ModelRoster &roster, Layout &layout) {
        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto mark = layout.marks.find(id);
            if (mark == layout.marks.end() || id == view.selected || agent.message.empty()) {
                m_places.erase(id);
                continue;
            }
            auto speech = WrapSpeech(type, agent.message, 190.0f);
            const auto cost = [&](const std::size_t place) {
                return HiddenCost(MakeCallout(mark->second.badge, speech, CALLOUT_PLACES[place]), layout.screen, layout.taken)
                       + 90.0f * static_cast<float>(place);
            };
            const std::size_t best = std::ranges::min(std::views::iota(std::size_t{0}, CALLOUT_PLACES.size()), {}, cost);
            const auto place = m_places.try_emplace(id, best).first;
            if (cost(best) + 900.0f < cost(place->second)) {
                place->second = best;
            }

            const auto callout = MakeCallout(mark->second.badge, speech, CALLOUT_PLACES[place->second]);
            layout.taken.push_back(CalloutBounds(callout));
            layout.messages.push_back(callout.text);
            layout.spoken.push_back({std::move(speech), callout, roster.color(agent.model)});
        }
        std::erase_if(m_places, [&](const auto &place) { return !view.snapshot.agents.contains(place.first); });
    }

    void AgentCards::drawOverlay(const render::FrameView &view, const Typography &type, const ModelRoster &roster, const Layout &layout) {
        for (const auto &line: layout.spoken) {
            const auto &text = line.callout.text;
            DrawHalo({text.x - 40, text.y - 24, text.width + 80, text.height + 48});
        }
        for (const auto &line: layout.spoken) {
            DrawPointer(line.callout, line.color);
        }
        const auto awayRight = layout.card && layout.card->onRight ? view.selected : std::nullopt;
        DrawThoughts(view, type, layout.marks, layout.messages, awayRight);
        for (const auto &[id, mark]: layout.marks) {
            if (id != view.selected) {
                DrawAgentBadge(type, id, roster.color(view.snapshot.agents.at(id).model), mark.badge, 10.0f, 13);
            }
        }
        for (const auto &[speech, callout, color]: layout.spoken) {
            DrawSpeech(type, speech, {callout.text.x, callout.text.y}, !callout.right);
        }
    }
}
