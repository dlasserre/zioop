#include "zioop/game/history.hpp"

import zioop.core.types;

namespace game {

    void History::addEntry(Entry entry) {
        entry.id = m_nextId++;
        m_entries.push_back(std::move(entry));
        if (m_entries.size() > MAX_ENTRIES) {
            m_entries.pop_front();
        }
    }

    std::vector<History::Entry> History::getEntries(std::size_t afterId) const {
        return m_entries
            | std::views::filter([afterId](const auto& entry) {return entry.id > afterId;})
            | std::ranges::to<std::vector<Entry>>();
    }

    std::optional<History::Entry> History::getLastSuccess() const {
        const auto it =
            std::ranges::find(m_entries.rbegin(), m_entries.rend(), true, &Entry::success);
        return it == m_entries.rend() ? std::nullopt: std::optional{*it};
    }

}
