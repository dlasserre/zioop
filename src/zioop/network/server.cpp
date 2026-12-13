#include <nlohmann/json.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "zioop/network/connection.hpp"
#include "zioop/network/protocol.hpp"
#include "zioop/network/serialization.hpp"
#include "zioop/network/server.hpp"

import std;
import zioop.core.errors;
import zioop.core.results;
import zioop.core.types;
import zioop.network.utils;

namespace network {
    namespace {
        std::string getClientIP(const sockaddr_in &client) {
            char ip[INET_ADDRSTRLEN]{};

            if (inet_ntop(
                    AF_INET,
                    &client.sin_addr,
                    ip,
                    sizeof(ip)
                ) == nullptr) {
                return {};
            }

            return ip;
        }

        std::optional<core::Type> parseResourceType(const int value) {
            switch (value) {
                case static_cast<int>(core::Type::APPLE):
                    return core::Type::APPLE;
                case static_cast<int>(core::Type::CAKE):
                    return core::Type::CAKE;
                case static_cast<int>(core::Type::MEAT):
                    return core::Type::MEAT;
                case static_cast<int>(core::Type::MAGIC_WATER):
                    return core::Type::MAGIC_WATER;
                default:
                    return std::nullopt;
            }
        }
    }

    template<typename T>
    static T getField(std::string_view name, const nlohmann::json &data) {
        return data.value(name, T{});
    }

    void Server::throwError(
        const Connection &connection,
        const core::AgentId &agentId,
        const core::Error &error
    ) {
        connection.send(Protocol::encode(
            Protocol::ResponseType::KO,
            serialize(core::Result{
                .agentId = agentId,
                .data = core::Result::Error{
                    .errorCode = error.code(),
                    .message = std::string(error.message())
                }
            })
        ));
    }

    Server::Server(
        std::string address,
        const std::uint16_t port,
        game::Matrix& matrix
    ) : m_game(std::move(matrix)),
        m_address(std::move(address)),
        m_port(port),
        m_dispatcher([this](core::ClientId clientId, const std::vector<std::byte> &frame) {
            std::shared_ptr<Connection> connection;
            {
                std::lock_guard lock(m_stateMutex);
                const auto it = std::ranges::find_if(
                    m_connections.begin(),
                    m_connections.end(),
                    [&](const auto &client) {
                        return client->getClientId() == clientId;
                    });
                if (it != m_connections.end()) {
                    connection = *it;
                }
            }
            if (connection) connection->send(frame);
        }) {
        WSADATA wsaData{};

        if (const int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
            result != 0) {
            throw std::runtime_error("WSAStartup failed");
        }

        m_socket = socket(
            AF_INET,
            SOCK_STREAM,
            IPPROTO_TCP
        );

        if (m_socket == INVALID_SOCKET) {
            WSACleanup();
            throw std::runtime_error("Could not create socket");
        }
    }

    void Server::processDisconnections() {
        std::queue<Connection *> pending;
        {
            std::lock_guard lock(m_disconnectionsMutex);
            pending.swap(m_disconnections);
        }

        while (!pending.empty()) {
            Connection *connection = pending.front();
            pending.pop();
            connection->join();

            std::shared_ptr<Connection> disconnected;
            {
                std::lock_guard lock(m_stateMutex);
                const auto connectionIt = std::ranges::find_if(
                    m_connections.begin(),
                    m_connections.end(),
                    [connection](const auto &value) {
                        return value.get() == connection;
                    });
                if (connectionIt != m_connections.end()) {
                    disconnected = std::move(*connectionIt);
                    m_connections.erase(connectionIt);
                }
            }

            if (disconnected) {
                m_game.removeClientAgent(disconnected->getClientId());
            }
        }
    }

    void Server::hello(
        Connection &connection,
        const Request &request
    ) {
        sendExpected(
            connection,
            request.agentId,
            m_game.initClient(request.clientId)
        );
    }

    void Server::move(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            const auto direction = request.body.at("direction").get<core::Direction>();
            sendExpected(
                connection,
                agentId,
                m_game.move(request.clientId, agentId, direction)
            );
        } catch (const nlohmann::json::exception &) {
            throwError(connection, agentId, core::Error{core::ErrorCode::INVALID_PAYLOAD});
        }
    }

    void Server::lookingAt(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;
        try {
            const auto direction = request.body.at("direction").get<core::Direction>();
            sendExpected(
                connection,
                agentId,
                m_game.look(request.clientId, agentId, direction)
            );
        } catch (const nlohmann::json::exception &) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, "An error occurred"});
        }
    }

    void Server::take(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            auto result = parseResourceType(request.body.at("type").get<int>())
                .transform([&]<typename T0>(T0 type) -> std::expected<T0, core::Error> {
                    return type;
                })
                .value_or(
                    std::unexpected(core::Error{
                        core::ErrorCode::GENERIC,
                        "An error occurred."
                    }
                ))
                .and_then([&](auto type) {
                    return m_game.take(request.clientId, agentId, type);
                });

            sendExpected(connection, agentId, std::move(result));
        } catch (const nlohmann::json::exception &) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, "An error occurred"});
        }
    }

    void Server::give(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            const auto targetId = request.body.at("target").get<core::AgentId>();

            auto result = parseResourceType(request.body.at("type").get<int>())
                .transform([&]<typename T0>(T0 type) -> std::expected<T0, core::Error> {
                    return type;
                })
                .value_or(
                    std::unexpected(
                        core::Error{
                        core::ErrorCode::GENERIC,
                        "An error occurred"
                    }
                ))
                .and_then([&](auto type) {
                    return m_game.give(
                        request.clientId,
                        agentId,
                        type,
                        targetId
                    );
                });

            sendExpected(connection, agentId, std::move(result));

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::inventory(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;
        const auto clientId = request.clientId;

        try {
            sendExpected(connection, agentId,m_game.inventory(
                clientId,
                agentId
            ));
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::heal(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            sendExpected(
                connection,
                agentId,
                m_game.heal(request.clientId, agentId)
            );
        } catch (nlohmann::json::exception &e) {
            throwError(
                connection,
                agentId,
                core::Error{core::ErrorCode::GENERIC, e.what()}
            );
        }
    }

    void Server::drop(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;
        const auto clientId = request.clientId;

        try {
            const auto& resources = request.body.at("resources");
            if (resources.empty()) {
                throwError(connection, agentId, core::Error{core::ErrorCode::INVALID_PAYLOAD});
                return;
            }
            std::vector<core::InventoryResource> list{};
            list.reserve(resources.size());
            for (const auto& resource: resources) {
                const auto type = parseResourceType(resource.at("type"));
                const auto quantity = static_cast<std::size_t>(resource.at("quantity"));

                if (quantity <= 0 || quantity > std::numeric_limits<std::size_t>::max() || !type) {
                    continue;
                }

                list.emplace_back(core::InventoryResource{
                    .type = *type,
                    .quantity = quantity
                });
            }

            sendExpected(
                connection,
                agentId,
                m_game.drop(clientId, agentId, list)
            );
        } catch (nlohmann::json::exception &e) {
            throwError(
                connection,
                agentId,
                core::Error{core::ErrorCode::GENERIC, e.what()}
            );
        }
    }

    void Server::invocation(
        Connection &connection,
        const Request &request
    ) {
        const core::AgentId agentId = request.agentId;
        const core::ClientId clientId = request.clientId;

        try {
            sendExpected(
                connection,
                agentId,
                m_game.instanciatAgent(clientId, agentId)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(
                connection,
                agentId,
                core::Error{core::ErrorCode::GENERIC, e.what()}
            );
        }
    }

    void Server::attack(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            const auto targetId = request.body.at("targetId").get<core::AgentId>();

            sendExpected(connection, agentId, m_game.attack(
                connection.getClientId(),
                agentId,
                targetId
            ));

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::broadcast(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            const auto _message = request.body.at("message").get<std::string>();

            if (_message.empty()) {
                throwError(connection, agentId, core::Error{core::ErrorCode::INVALID_PAYLOAD});
                return;
            }

            if (_message.size() > MAX_MESSAGE_SIZE) {
                throwError(connection, agentId,core::Error{core::ErrorCode::MESSAGE_TOO_LONG});
                return;
            }

            sendExpected(connection, agentId, m_game.broadcast(
                connection.getClientId(),
                agentId,
                _message
            ));
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::ritual(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            sendExpected(
                connection,
                agentId,
                m_game.ritual(request.clientId, agentId)
            );

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, agentId, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::getMatrix(
        Connection &connection,
        const Request &
    ) {
        connection.send(
            Protocol::encode(
                Protocol::ResponseType::OK,
                serialize(m_game.getMatrix())
            )
        );
    }

    void Server::Start() {
        sockaddr_in serverAddress{};

        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = toNetwork(m_port);

        if (inet_pton(
                AF_INET,
                m_address.c_str(),
                &serverAddress.sin_addr
            ) != 1) {
            throw std::runtime_error("Invalid server address");
        }

        if (bind(
                m_socket,
                reinterpret_cast<sockaddr *>(&serverAddress),
                sizeof(serverAddress)
            ) == SOCKET_ERROR) {
            throw std::runtime_error("Unable to bind socket");
        }

        if (listen(m_socket, SOMAXCONN) == SOCKET_ERROR) {
            throw std::runtime_error("Unable to listen");
        }

        m_running = true;

        while (m_running) {
            sockaddr_in clientAddress{};
            int clientAddressSize = sizeof(clientAddress);

            const SOCKET clientSocket = accept(
                m_socket,
                reinterpret_cast<sockaddr *>(&clientAddress),
                &clientAddressSize
            );

            if (clientSocket == INVALID_SOCKET) {
                if (!m_running) {
                    break;
                }
                std::println(stderr, "accept() failed: {}\n", WSAGetLastError());
                continue;
            }

            std::string ip = getClientIP(clientAddress);

            const std::uint16_t port =
                    toNetwork(clientAddress.sin_port);

            auto lambda = [this](Connection &connection, const Protocol::Frame &frame) {
                handleFrame(connection, frame);
            };

            auto onDisconnect = [this](Connection &disconnectedConnection) {
                std::lock_guard lock_guard(m_disconnectionsMutex);
                m_disconnections.push(&disconnectedConnection);
                std::println("Client disconnected pulled into cleaning queue");
            };

            auto connection = std::make_shared<Connection>(
                clientSocket,
                ip,
                port,
                lambda,
                onDisconnect,
                core::ClientId{m_nextClientId++}
            );
            std::println(stdout, "New client connected ip={} on port={}\n", ip, port);
            {
                Connection *connectionPtr = connection.get();
                std::lock_guard lock(m_stateMutex);
                if (!m_running) {
                    break;
                }
                m_connections.push_back(connection);
                connectionPtr->start();
            }
        }
    }

    void Server::tick() {
        processDisconnections();
        m_game.tick(std::chrono::steady_clock::now());
        m_dispatcher.dispatch(m_game.drainEvents());
    }

    void Server::handleFrame(
        Connection &connection,
        const Protocol::Frame &frame
    ) {
        const Protocol::Message message{
            .header = {
                .type = static_cast<Protocol::MessageType>(frame.type),
                .length = static_cast<std::uint32_t>(frame.payload.size())
            },
            .payload = frame.payload
        };

        handleMessage(connection, message);
    }

    const std::unordered_map<Protocol::MessageType, Server::Route> Server::m_routes{
        {Protocol::MessageType::HELLO, {.handler = &Server::hello, .command = std::nullopt}},
        {Protocol::MessageType::MOVE, {.handler = &Server::move, .command = game::GameCommand::MOVE}},
        {Protocol::MessageType::GET_MATRIX, {.handler = &Server::getMatrix, .command = std::nullopt}},
        {Protocol::MessageType::DISCONNECT, {.handler = &Server::disconnect, .command = std::nullopt}},
        {Protocol::MessageType::LOOK, {.handler = &Server::lookingAt, .command = game::GameCommand::LOOK}},
        {Protocol::MessageType::TAKE, {.handler = &Server::take, .command = game::GameCommand::TAKE}},
        {Protocol::MessageType::INVENTORY, {.handler = &Server::inventory, .command = game::GameCommand::INVENTORY}},
        {Protocol::MessageType::RITUAL, {.handler = &Server::ritual, .command = game::GameCommand::RITUAL}},
        {Protocol::MessageType::ATTACK, {.handler = &Server::attack, .command = game::GameCommand::ATTACK}},
        {Protocol::MessageType::INVOCATION, {.handler = &Server::invocation, .command = game::GameCommand::INVOCATION}},
        {Protocol::MessageType::BROADCAST, {.handler = &Server::broadcast, .command = game::GameCommand::BROADCAST}},
        {Protocol::MessageType::GIVE, {.handler = &Server::give, .command = game::GameCommand::GIVE}},
        {Protocol::MessageType::HEAL, {.handler = &Server::heal, .command = game::GameCommand::HEAL}},
        {Protocol::MessageType::DROP, {.handler = &Server::drop, .command = game::GameCommand::DROP}}
    };

    std::expected<void, core::Error> Server::validateAgent(
        const core::AgentId agentId,
        const core::ClientId clientId
    ) {
        if (m_game.getAgentClientId(agentId) != clientId) {
            return std::unexpected(core::Error{core::ErrorCode::GENERIC, ""});
        }

        return {};
    }



    Request Server::parseRequest(
        const Connection &connection,
        const Protocol::Message &message
    ) {
        auto data = message.getData();
        return Request{
            .agentId = getField<core::AgentId>("agentID", data),
            .clientId = connection.getClientId(),
            .body = std::move(data)
        };
    }

    void Server::handleMessage(
        Connection &connection,
        const Protocol::Message &message
    ) {
        try {
            const auto it = m_routes.find(message.header.type);

            if (it == m_routes.end()) {
                connection.send(Protocol::encode(
                    Protocol::ResponseType::KO,
                    "Unknown or unsupported message type"
                ));
                return;
            }
            const auto &[handler, command] = it->second;
            const auto request = parseRequest(connection, message);

            if (command) {
                auto result = validateAgent(request.agentId, request.clientId)
                    .and_then([&]() -> std::expected<void, core::Error> {
                        const auto start = m_game.reserve(
                            request.clientId,
                            request.agentId,
                            *command
                        );
                        if (!start) {
                            return std::unexpected(core::Error{core::ErrorCode::GENERIC, "Can run command"});
                        }
                        std::this_thread::sleep_until(*start);
                        return {};
                    });

                if (!result) {
                    throwError(connection, request.agentId, result.error());
                    return;
                }
            }
            std::invoke(handler, this, connection, request);

        } catch (const std::exception &e) {
            throwError(connection, core::AgentId{0}, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::disconnect(
        Connection &connection,
        const Request &
    ) {
        connection.requestStop();
    }

    void Server::stop() {
        m_running = false;

        if (m_socket != INVALID_SOCKET) {
            shutdown(m_socket, SD_BOTH);
            closesocket(m_socket);
            m_socket = INVALID_SOCKET;
        }

        std::vector<std::shared_ptr<Connection> > connections;
        {
            std::lock_guard lock(m_stateMutex);
            connections = m_connections;
        }

        for (const auto &connection: connections) {
            connection->requestStop();
        }

        for (const auto &connection: connections) {
            connection->join();
        }
    }

    Server::~Server() {
        stop();
        m_connections.clear();
        WSACleanup();
    }
}
