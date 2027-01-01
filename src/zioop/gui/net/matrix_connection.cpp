#include <nlohmann/json.hpp>

#include "zioop/gui/net/matrix_connection.hpp"

#include "zioop/gui/net/history_parser.hpp"
#include "zioop/gui/net/snapshot_parser.hpp"
#include "zioop/network/protocol.hpp"

import std;
import zioop.network.utils;

namespace gui::net {
    namespace {
        constexpr auto GET_HISTORY = static_cast<network::Protocol::MessageType>(15);
    }

    MatrixConnection::MatrixConnection() {
        WSADATA wsaData{};
        const int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
        if (result != 0) {
            throw std::runtime_error("WSAStartup() failed: " + std::to_string(result));
        }
    }

    MatrixConnection::Response MatrixConnection::exchange(
        const network::Protocol::MessageType type,
        const std::string &body
    ) {
        using Protocol = network::Protocol;
        const auto message = Protocol::encode(type, body);
        std::size_t totalSent = 0;
        while (totalSent < message.size()) {
            const int sent = send(m_socket,
                                  reinterpret_cast<const char *>(message.data() + totalSent),
                                  static_cast<int>(message.size() - totalSent), 0);
            if (sent <= 0) {
                throw std::runtime_error("send() failed: " + std::to_string(WSAGetLastError()));
            }
            totalSent += static_cast<std::size_t>(sent);
        }

        std::uint16_t networkType{};
        std::uint32_t networkLength{};
        receiveExactly(reinterpret_cast<char *>(&networkType), sizeof(networkType));
        receiveExactly(reinterpret_cast<char *>(&networkLength), sizeof(networkLength));
        const auto length = network::toHost(networkLength);
        if (length > 1024 * 1024) {
            throw std::runtime_error("Response payload too large");
        }

        std::string payload(length, '\0');
        receiveExactly(payload.data(), static_cast<int>(payload.size()));
        return {static_cast<Protocol::ResponseType>(network::toHost(networkType)), std::move(payload)};
    }

    scene::MatrixSnapshot MatrixConnection::request() {
        using Protocol = network::Protocol;
        try {
            if (m_socket == INVALID_SOCKET) {
                open();
            }

            const auto [type, payload] = exchange(Protocol::MessageType::GET_MATRIX, "{}");
            if (type == Protocol::ResponseType::KO) {
                throw std::runtime_error("GET_MATRIX rejected: " + payload);
            }
            if (type != Protocol::ResponseType::OK && type != Protocol::ResponseType::MATRIX_STATE) {
                throw std::runtime_error("Unexpected response to GET_MATRIX");
            }
            return parseSnapshot(nlohmann::json::parse(payload));
        } catch (...) {
            close();
            throw;
        }
    }

    std::expected<scene::HistoryBatch, std::string> MatrixConnection::requestHistory(
        const std::size_t agentId,
        const std::size_t since
    ) {
        using Protocol = network::Protocol;
        Response response;
        try {
            if (m_socket == INVALID_SOCKET) {
                open();
            }
            response = exchange(GET_HISTORY, nlohmann::json{{"agentID", agentId}, {"since", since}}.dump());
        } catch (...) {
            close();
            throw;
        }

        if (response.type != Protocol::ResponseType::OK) {
            return std::unexpected("GET_HISTORY rejected: " + response.payload);
        }
        try {
            auto batch = parseHistory(nlohmann::json::parse(response.payload));
            batch.since = since;
            return batch;
        } catch (const std::exception &error) {
            return std::unexpected(std::format("Invalid GET_HISTORY response: {}", error.what()));
        }
    }

    void MatrixConnection::open() {
        m_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (m_socket == INVALID_SOCKET) {
            throw std::runtime_error("socket() failed: " + std::to_string(WSAGetLastError()));
        }
        const DWORD timeoutMs = 2000;
        if (setsockopt(m_socket, SOL_SOCKET, SO_RCVTIMEO,
                       reinterpret_cast<const char *>(&timeoutMs), sizeof(timeoutMs)) == SOCKET_ERROR ||
            setsockopt(m_socket, SOL_SOCKET, SO_SNDTIMEO,
                       reinterpret_cast<const char *>(&timeoutMs), sizeof(timeoutMs)) == SOCKET_ERROR) {
            throw std::runtime_error("setsockopt() failed: " + std::to_string(WSAGetLastError()));
        }

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = network::toNetwork(std::uint16_t{9090});
        inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
        if (::connect(m_socket, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == SOCKET_ERROR) {
            throw std::runtime_error("connect() failed: " + std::to_string(WSAGetLastError()));
        }
    }

    void MatrixConnection::close() {
        if (m_socket != INVALID_SOCKET) {
            shutdown(m_socket, SD_SEND);
            closesocket(m_socket);
            m_socket = INVALID_SOCKET;
        }
    }

    void MatrixConnection::receiveExactly(char *buffer, int size) const {
        int totalReceived = 0;
        while (totalReceived < size) {
            const int received = recv(m_socket, buffer + totalReceived, size - totalReceived, 0);
            if (received == SOCKET_ERROR) {
                throw std::runtime_error("recv() failed: " + std::to_string(WSAGetLastError()));
            }
            if (received == 0) {
                throw std::runtime_error("Server disconnected");
            }
            totalReceived += received;
        }
    }

    MatrixConnection::~MatrixConnection() {
        close();
        WSACleanup();
    }
}
