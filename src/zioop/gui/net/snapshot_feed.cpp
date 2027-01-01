#include "zioop/gui/net/matrix_connection.hpp"

#include "zioop/gui/net/snapshot_feed.hpp"

import std;


namespace gui::net {
    SnapshotFeed::SnapshotFeed() : m_connection(std::make_unique<MatrixConnection>()) {
    }

    SnapshotFeed::~SnapshotFeed() = default;

    std::optional<Update> SnapshotFeed::receive() {
        if (!m_request.valid() ||
            m_request.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            return std::nullopt;
        }

        try {
            auto update = m_request.get();
            if (update.history) {
                m_restartHistory = false;
            }
            return update;
        } catch (const std::exception &error) {
            std::println(std::cerr, "{}", error.what());
            m_restartHistory = true;
            retryLater();
            return std::nullopt;
        }
    }

    void SnapshotFeed::requestIfDue(const Clock::time_point now, const scene::AgentHistory &history) {
        if (!m_request.valid() && now >= m_nextRequest) {
            const std::size_t since = m_restartHistory ? 0 : history.lastId();
            m_request = std::async(std::launch::async, [this, agent = history.agent(), since] {
                return fetch(agent, since);
            });

            m_nextRequest = now + zioop::REFRESH_INTERVAL;
        }
    }

    Update SnapshotFeed::fetch(const std::optional<std::size_t> agent, const std::size_t since) {
        Update update{.snapshot = m_connection->request()};
        if (!agent || !update.snapshot.agents.contains(*agent) || Clock::now() < m_nextHistory) {
            return update;
        }

        if (auto history = m_connection->requestHistory(*agent, since)) {
            update.history = std::move(*history);
            m_historyError.clear();
        } else {
            m_nextHistory = Clock::now() + std::chrono::seconds(2);
            if (m_historyError != history.error()) {
                m_historyError = history.error();
                std::println(std::cerr, "{}", m_historyError);
            }
        }
        return update;
    }

    void SnapshotFeed::retryLater() {
        m_nextRequest = Clock::now() + std::chrono::seconds(2);
    }
}
