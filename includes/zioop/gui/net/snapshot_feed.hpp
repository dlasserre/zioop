#pragma once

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

    class SnapshotFeed {
    public:
        SnapshotFeed();

        ~SnapshotFeed();

        SnapshotFeed(const SnapshotFeed &) = delete;

        SnapshotFeed &operator=(const SnapshotFeed &) = delete;

        [[nodiscard]] std::optional<MatrixSnapshot> receive();

        void requestIfDue(Clock::time_point now);

        void retryLater();

    private:
        std::unique_ptr<MatrixConnection> m_connection;
        std::future<MatrixSnapshot> m_request;
        Clock::time_point m_nextRequest{Clock::now()};
    };
}
