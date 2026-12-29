#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"
#include "zioop/gui/typography.hpp"

import std;


namespace gui::ui {
    struct ModelEntry {
        std::string name{};
        std::size_t count{};
        Color color{};
    };

    class ModelRoster {
    public:
        void record(const MatrixSnapshot &snapshot);

        [[nodiscard]] Color color(const std::string &model) const;

        [[nodiscard]] const std::vector<ModelEntry> &entries() const {
            return m_entries;
        }

    private:
        std::vector<ModelEntry> m_entries{};
        std::size_t m_nextColor{0};
    };

    std::string ModelSummary(const std::string &clock, const ModelRoster &roster);
    Rectangle ModelHeaderBounds(const Typography &typography, const std::string &summary);
    void DrawModelBar(const Typography &typography, const ModelRoster &roster, const std::string &summary, bool expanded);
    Rectangle ModelListBounds(const ModelRoster &roster);
}
