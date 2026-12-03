#include <nlohmann/json.hpp>
#include "zioop/gui/matrix_connection.hpp"


#include "zioop/network/protocol.hpp"


#include "zioop/gui/renderer.hpp"

import std;
import zioop.network.utils;

namespace gui {
    static std::size_t readUnsigned(const nlohmann::json &value) {
        if (!value.is_number_integer() || value < 0) {
            throw std::runtime_error("Expected a non-negative integer in GET_MATRIX");
        }
        return value.get<std::size_t>();
    }

    static MatrixConnection::MatrixSnapshot parseMatrix(const nlohmann::json &response) {
        const auto &matrix = response.at("matrix");
        MatrixConnection::MatrixSnapshot snapshot;
        snapshot.width = readUnsigned(matrix.at("xSize"));
        snapshot.height = readUnsigned(matrix.at("ySize"));
        if (snapshot.width == 0 || snapshot.height == 0 ||
            snapshot.width > 65536 / snapshot.height) {
            throw std::runtime_error("Invalid or too large matrix dimensions");
        }

        const auto &agents = matrix.at("data").at("agents");
        if (!agents.is_array()) {
            throw std::runtime_error("GET_MATRIX data.agents must be an array");
        }

        for (const auto &entry: agents) {
            const auto id = readUnsigned(entry.at("agentId"));
            const auto &position = entry.at("position");
            MatrixConnection::AgentView agent;
            agent.x = readUnsigned(position.at("x"));
            agent.y = readUnsigned(position.at("y"));
            const auto subCell = readUnsigned(entry.at("subCell"));
            if (agent.x >= snapshot.width || agent.y >= snapshot.height ||
                subCell >= CELL_OFFSETS.size()) {
                throw std::runtime_error("Agent position outside the matrix");
            }
            const auto offset = CELL_OFFSETS[subCell];
            agent.position = {
                (static_cast<float>(agent.x) + offset.x) * zioop::CELL_SIZE,
                0.05f,
                (static_cast<float>(agent.y) + offset.y) * zioop::CELL_SIZE
            };
            // Absents tant que le serveur n'envoie pas les actions : pas d'animation d'action.
            if (entry.contains("actionCount")) {
                agent.action = entry.at("action").get<std::string>();
                agent.actionCount = readUnsigned(entry.at("actionCount"));
            }
            agent.health = entry.at("health").get<int>();
            if (entry.contains("level")) {
                agent.level = readUnsigned(entry.at("level"));
            }
            agent.maxHealth = entry.contains("maxHealth")
                                  ? entry.at("maxHealth").get<int>()
                                  : 100 + static_cast<int>(std::max<std::size_t>(agent.level, 1) - 1) * 25;
            if (entry.contains("teamId")) {
                agent.teamId = readUnsigned(entry.at("teamId"));
            }
            // Le niveau peut être fourni sans état de rituel.
            if (entry.contains("ritual")) {
                agent.ritual = entry.at("ritual").get<bool>();
            }
            if (const auto look = entry.find("look"); look != entry.end() && look->is_object()) {
                agent.lookDirection = look->at("direction").get<int>();
                agent.lookCount = readUnsigned(look->at("count"));
            }
            if (const auto attack = entry.find("attack"); attack != entry.end() && attack->is_object()) {
                agent.attackTarget = readUnsigned(attack->at("targetId"));
                agent.attackCount = readUnsigned(attack->at("count"));
            }
            if (const auto message = entry.find("message");
                message != entry.end() && message->is_string()) {
                agent.message = message->get<std::string>();
            }
            // Les anciens snapshots représentent un inventaire vide par null.
            if (const auto inventory = entry.find("inventory");
                inventory != entry.end() && !inventory->is_null()) {
                if (!inventory->is_array()) {
                    throw std::runtime_error("Agent inventory must be an array");
                }
                for (const auto &item: *inventory) {
                    agent.inventory.push_back({
                        .type = item.at("type").get<int>(),
                        .quantity = readUnsigned(item.at("quantity"))
                    });
                }
                std::ranges::sort(agent.inventory, {}, &MatrixConnection::InventoryItem::type);
            }
            if (!snapshot.agents.emplace(id, agent).second) {
                throw std::runtime_error("Duplicate agent ID in GET_MATRIX");
            }
        }

        const auto& resources = matrix.at("data").at("resources");

        if (!resources.is_array()) {
            throw std::runtime_error("Resources must be an array");
        }

        for (const auto& entry : resources) {
            const auto& position = entry.at("position");
            const auto x = readUnsigned(position.at("x"));
            const auto y = readUnsigned(position.at("y"));
            const auto subCell = readUnsigned(entry.at("subCell"));

            if (x >= snapshot.width || y >= snapshot.height ||
                subCell >= CELL_OFFSETS.size()) {
                throw std::runtime_error("Resource outside the matrix");
            }

            const auto offset = CELL_OFFSETS[subCell];

            snapshot.resources.push_back({
                .type = entry.at("type").get<int>(),
                .position = {
                    (static_cast<float>(x) + offset.x) * zioop::CELL_SIZE,
                    0.12f,
                    (static_cast<float>(y) + offset.y) * zioop::CELL_SIZE
                }
            });
        }

        return snapshot;
    }

    MatrixConnection::MatrixConnection() {
        WSADATA wsaData{};
        const int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
        if (result != 0) {
            throw std::runtime_error("WSAStartup() failed: " + std::to_string(result));
        }
    }

    MatrixConnection::MatrixSnapshot MatrixConnection::request() {
        using Protocol = network::Protocol;
        try {
            if (m_socket == INVALID_SOCKET) {
                open();
            }

            const auto message = Protocol::encode(Protocol::MessageType::GET_MATRIX, "{}");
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
            const auto type = static_cast<Protocol::ResponseType>(network::toHost(networkType));
            const auto length = network::toHost(networkLength);
            if (length > 1024 * 1024) {
                throw std::runtime_error("Response payload too large");
            }

            std::string payload(length, '\0');
            receiveExactly(payload.data(), static_cast<int>(payload.size()));
            if (type == Protocol::ResponseType::KO) {
                throw std::runtime_error("GET_MATRIX rejected: " + payload);
            }
            if (type != Protocol::ResponseType::OK && type != Protocol::ResponseType::MATRIX_STATE) {
                throw std::runtime_error("Unexpected response to GET_MATRIX");
            }
            // std::cout << "GET_MATRIX: " << payload << std::endl;
            return parseMatrix(nlohmann::json::parse(payload));
        } catch (...) {
            close();
            throw;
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
