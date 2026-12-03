#include <nlohmann/json.hpp>
#include "zioop/network/event_dispatcher.hpp"


#include "zioop/network/protocol.hpp"
#include "zioop/network/serialization.hpp"

import std;

namespace network {
    EventDispatcher::EventDispatcher(Sender sender) : m_sender(std::move(sender)) {
    }

    template <typename T>
    void EventDispatcher::send(const T &event) const {
        m_sender(
            event.clientId,
            Protocol::encode(
                Protocol::ResponseType::EVENT,
                serialize(event)
            )
        );
    }

    void EventDispatcher::dispatch(const std::vector<core::Event> &events) const {
        for (const auto &event: events) {
            send(event);
        }
    }
}
