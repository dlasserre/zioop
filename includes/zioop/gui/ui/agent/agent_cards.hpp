#pragma once

#include "zioop/gui/ui/agent/selected_card.hpp"
#include "zioop/gui/ui/agent/speech_callout.hpp"
#include "zioop/gui/ui/model_bar.hpp"

import std;

namespace gui::ui {
    class AgentCards {
    public:
        void draw(const render::FrameView &view, const Typography &typography, const ModelRoster &roster, float rightEdge);

    private:
        struct SpokenLine {
            Speech speech;
            Callout callout;
            Color color;
        };

        struct Layout {
            Rectangle screen;
            AgentMarkers marks;
            std::vector<Rectangle> taken;
            std::vector<Rectangle> messages;
            std::optional<CardPlace> card;
            Speech selectedSpeech;
            std::vector<SpokenLine> spoken;
        };

        static void placeMarkers(const render::FrameView &view, Layout &layout);

        static void placeSelected(const render::FrameView &view, const Typography &typography, float rightEdge, Layout &layout);

        void placeSpeeches(const render::FrameView &view, const Typography &typography, const ModelRoster &roster, Layout &layout);

        static void drawOverlay(const render::FrameView &view, const Typography &typography, const ModelRoster &roster, const Layout &layout);

        std::map<std::size_t, std::size_t> m_places{};
    };
}
