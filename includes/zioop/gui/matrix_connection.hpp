#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <winsock2.h>
#include <ws2tcpip.h>

#include <raylib.h>


#include "zioop/network/client.hpp"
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

    private:
        SOCKET m_socket = INVALID_SOCKET;

        void close();

        void open();

        void receiveExactly(char *buffer, int size) const;
    };
}
