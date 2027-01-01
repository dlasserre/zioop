#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <winsock2.h>
#include <ws2tcpip.h>

#include <raylib.h>


#include "zioop/network/client.hpp"
#include "zioop/network/protocol.hpp"
#include "zioop/gui/scene/history.hpp"
#include "zioop/gui/scene/snapshot.hpp"

import std;

namespace gui::net {

    class MatrixConnection {
    public:

        MatrixConnection();

        MatrixConnection(const MatrixConnection &) = delete;

        MatrixConnection &operator=(const MatrixConnection &) = delete;

        ~MatrixConnection();

        scene::MatrixSnapshot request();

        std::expected<scene::HistoryBatch, std::string> requestHistory(std::size_t agentId, std::size_t since);

    private:
        SOCKET m_socket = INVALID_SOCKET;

        struct Response {
            network::Protocol::ResponseType type{};
            std::string payload;
        };

        Response exchange(network::Protocol::MessageType type, const std::string &body);

        void close();

        void open();

        void receiveExactly(char *buffer, int size) const;
    };
}
