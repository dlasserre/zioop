#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <winsock2.h>
#include <ws2tcpip.h>

#include <raylib.h>


#include "zioop/network/client.hpp"
#include "zioop/network/protocol.hpp"
#include "zioop/gui/history.hpp"
#include "zioop/gui/snapshot.hpp"

import std;

namespace gui {

    class MatrixConnection {
    public:
        using InventoryItem = gui::InventoryItem;
        using AgentView = gui::AgentView;
        using ResourceView = gui::ResourceView;
        using MatrixSnapshot = gui::MatrixSnapshot;

        MatrixConnection();

        MatrixConnection(const MatrixConnection &) = delete;

        MatrixConnection &operator=(const MatrixConnection &) = delete;

        ~MatrixConnection();

        MatrixSnapshot request();

        // Actions of an agent after the given number. A refusal by the server is an error in the result,
        // not an exception: the connection stays usable for the matrix.
        std::expected<HistoryBatch, std::string> requestHistory(std::size_t agentId, std::size_t since);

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
