#include "zioop/gui/matrix_connection.hpp"

#include "zioop/gui/net/snapshot_feed.hpp"

import std;


namespace gui::net {
    SnapshotFeed::SnapshotFeed() : m_connection(std::make_unique<MatrixConnection>()) {
    }

    SnapshotFeed::~SnapshotFeed() = default;

    std::optional<MatrixSnapshot> SnapshotFeed::receive() {
        if (!m_request.valid() ||
            m_request.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            return std::nullopt;
        }

        try {
            return m_request.get();
        } catch (const std::exception &error) {
            std::println(std::cerr, "{}", error.what());
            retryLater();
            return std::nullopt;
        }
    }

    void SnapshotFeed::requestIfDue(const Clock::time_point now) {
        if (!m_request.valid() && now >= m_nextRequest) {
            m_request = std::async(std::launch::async, [this] {
                return m_connection->request();
            });

            m_nextRequest = now + zioop::REFRESH_INTERVAL;
        }
    }

    void SnapshotFeed::retryLater() {
        m_nextRequest = Clock::now() + std::chrono::seconds(2);
    }
}
