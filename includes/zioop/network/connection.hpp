#pragma once

#include <winsock2.h>

#include "zioop/network/protocol.hpp"

import std;
import zioop.core.types;

namespace network {
    class Connection {
    public:
        using FrameHandler = std::function<
            void(Connection &, const Protocol::Frame &)
        >;

        using DisconnectHandler = std::function<
            void(Connection&)
        >;

        Connection(
            SOCKET socket,
            std::string ip,
            std::uint16_t port,
            FrameHandler frameHandler,
            DisconnectHandler disconnectHandler,
            std::optional<core::ClientId> clientId = std::nullopt
        );

        ~Connection();

        [[nodiscard]] core::ClientId getClientId() const {
            return m_clientId.value();
        }

        [[nodiscard]] const std::string &getModel() const { return m_model;}

        void setModel(std::string model) { m_model = std::move(model);}

        void send(const std::vector<std::byte>& data) const;

        void start();

        void run();

        void requestStop();

        void join();

    private:
        const std::optional<core::ClientId> m_clientId{};
        std::atomic<SOCKET> m_socket{INVALID_SOCKET};

        mutable std::mutex m_sendMutex{};

        std::string m_ip{};
        std::uint16_t m_port{};
        std::thread m_thread{};

        std::string m_model{};

        std::vector<std::byte> m_receiveBuffer{};

        std::atomic_bool m_running{false};

        FrameHandler m_frameHandler{};
        DisconnectHandler m_disconnectHandler{};
    };
}
















