#pragma once

#include "zioop/gui/history.hpp"
#include "zioop/gui/snapshot.hpp"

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
        MatrixSnapshot snapshot;
        std::optional<HistoryBatch> history{};
    };

    class SnapshotFeed {
    public:
        SnapshotFeed();

        ~SnapshotFeed();

        SnapshotFeed(const SnapshotFeed &) = delete;

        SnapshotFeed &operator=(const SnapshotFeed &) = delete;

        [[nodiscard]] std::optional<Update> receive();

        // Also asks for the actions of the followed agent, if there is one.
        void requestIfDue(Clock::time_point now, const AgentHistory &history);

        void retryLater();

    private:
        [[nodiscard]] Update fetch(std::optional<std::size_t> agent, std::size_t since);

        std::unique_ptr<MatrixConnection> m_connection;
        std::future<Update> m_request;
        Clock::time_point m_nextRequest{Clock::now()};
        bool m_restartHistory{false}; // After a cut, the server may have restarted: its numbers too.
        // Only touched by the request in flight.
        Clock::time_point m_nextHistory{};
        std::string m_historyError{};
    };
}
