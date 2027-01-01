#pragma once

#include "zioop/gui/scene/history.hpp"
#include "zioop/gui/scene/snapshot.hpp"

import std;


namespace zioop {
    inline constexpr auto REFRESH_INTERVAL = std::chrono::milliseconds(250);
}

namespace gui {
    class MatrixConnection;
}

namespace gui::net {
    using Clock = std::chrono::steady_clock;

    struct Update {
        scene::MatrixSnapshot snapshot;
        std::optional<scene::HistoryBatch> history{};
    };

    class SnapshotFeed {
    public:
        SnapshotFeed();

        ~SnapshotFeed();

        SnapshotFeed(const SnapshotFeed &) = delete;

        SnapshotFeed &operator=(const SnapshotFeed &) = delete;

        [[nodiscard]] std::optional<Update> receive();

        void requestIfDue(Clock::time_point now, const scene::AgentHistory &history);

        void retryLater();

    private:
        [[nodiscard]] Update fetch(std::optional<std::size_t> agent, std::size_t since);

        std::unique_ptr<MatrixConnection> m_connection;
        std::future<Update> m_request;
        Clock::time_point m_nextRequest{Clock::now()};
        bool m_restartHistory{false};
        Clock::time_point m_nextHistory{};
        std::string m_historyError{};
    };
}
