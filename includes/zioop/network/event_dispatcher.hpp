#pragma once


import std;
import zioop.core.types;
import zioop.core.events;

namespace network {

    class EventDispatcher {
    public:

        using Sender = std::function<void(
            core::ClientId clientId,
            const std::vector<std::byte> &frame
        )>;

        explicit EventDispatcher(Sender sender);

        void dispatch(const std::vector<core::Event> &events) const;

    private:
        template <typename T>
        void send(const T &event) const;

        Sender m_sender;
    };

}
