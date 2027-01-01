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

        std::optional<core::Type> parseResourceType(const std::int64_t value) {
            switch (value) {
                case std::to_underlying(core::Type::APPLE):
                case std::to_underlying(core::Type::CAKE):
                case std::to_underlying(core::Type::MEAT):
                case std::to_underlying(core::Type::MAGIC_WATER):
                    return static_cast<core::Type>(value); // NOLINT(cppcoreguidelines-narrowing-conversions)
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
        const Request &request,
        const core::Error &error
    ) {
        connection.send(Protocol::encode(
            Protocol::ResponseType::KO,
            withRequestId(
                serialize(core::Result{
                    .agentId = request.agent_id,
                    .data = core::Result::Error{
                        .errorCode = error.code(),
                        .message = std::string(error.message())
                    }
                }),
                request
            )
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

    nlohmann::json Server::withRequestId(nlohmann::json payload, const Request &request) {
        if (request.request_id) payload["requestId"] = *request.request_id;
        return payload;
    }

    void Server::hello(
        Connection &connection,
        const Request &request
    ) {
        try {
            auto model = request.body.value("model", std::string{});
            if (model.size() > MAX_MODEL_SIZE) {
                throwError(connection, request, core::Error{core::ErrorCode::GENERIC, "Model name too long"});
                return;
            }
            {
                std::lock_guard lock(m_stateMutex);
                connection.setModel(model);
            }

            sendExpected(
                connection,
                request,
                m_game.initClient(request.client_id)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }

    }

    void Server::move(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

        try {
            const auto direction = request.body.at("direction").get<core::Direction>();
            sendExpected(
                connection,
                request,
                m_game.move(request.client_id, agentId, direction)
            );
        } catch (const nlohmann::json::exception &) {
            throwError(connection, request, core::Error{core::ErrorCode::INVALID_PAYLOAD});
        }
    }

    void Server::lookingAt(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;
        try {
            const auto direction = request.body.at("direction").get<core::Direction>();
            sendExpected(
                connection,
                request,
                m_game.look(request.client_id, agentId, direction)
            );
        } catch (const nlohmann::json::exception &) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, "An error occurred"});
        }
    }

    void Server::take(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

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
                    return m_game.take(request.client_id, agentId, type);
                });

            sendExpected(connection, request, std::move(result));
        } catch (const nlohmann::json::exception &) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, "An error occurred"});
        }
    }

    void Server::give(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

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
                        request.client_id,
                        agentId,
                        type,
                        targetId
                    );
                });

            sendExpected(connection, request, std::move(result));

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::inventory(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;
        const auto clientId = request.client_id;

        try {
            sendExpected(connection, request,m_game.inventory(
                clientId,
                agentId
            ));
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::heal(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

        try {
            sendExpected(
                connection,
                request,
                m_game.heal(request.client_id, agentId)
            );
        } catch (nlohmann::json::exception &e) {
            throwError(
                connection,
                request,
                core::Error{core::ErrorCode::GENERIC, e.what()}
            );
        }
    }

    void Server::drop(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;
        const auto clientId = request.client_id;

        try {
            const auto& resources = request.body.at("resources");
            if (resources.empty()) {
                throwError(connection, request, core::Error{core::ErrorCode::INVALID_PAYLOAD});
                return;
            }
            std::vector<core::InventoryResource> list{};
            list.reserve(resources.size());
            for (const auto& resource: resources) {
                const auto& rawType = resource.at("type");
                const auto& rawQuantity = resource.at("quantity");

                if (!rawQuantity.is_number_integer()) {
                    throwError(connection, request, core::Error{core::ErrorCode::INVALID_QUANTITY, rawQuantity.dump()});
                    return;
                }

                if (!rawType.is_number_integer()) {
                    throwError(connection, request, core::Error{core::ErrorCode::INVALID_RESOURCE, rawType.dump()});
                    return;
                }

                const auto quantity = rawQuantity.get<std::int64_t>();
                const auto type = parseResourceType(rawType.get<std::int64_t>());

                if (!type) {
                    throwError(connection, request, core::Error{core::ErrorCode::INVALID_RESOURCE, rawType.dump()});
                    return;
                }

                if (quantity <= 0) {
                    throwError(connection, request, core::Error{core::ErrorCode::INVALID_QUANTITY, quantity});
                    return;
                }

                list.emplace_back(core::InventoryResource{
                    .type = *type,
                    .quantity = static_cast<std::size_t>(quantity)
                });
            }

            sendExpected(
                connection,
                request,
                m_game.drop(clientId, agentId, list)
            );
        } catch (nlohmann::json::exception &e) {
            throwError(
                connection,
                request,
                core::Error{core::ErrorCode::GENERIC, e.what()}
            );
        }
    }

    void Server::invocation(
        Connection &connection,
        const Request &request
    ) {
        const core::AgentId agentId = request.agent_id;
        const core::ClientId clientId = request.client_id;

        try {
            sendExpected(
                connection,
                request,
                m_game.instanciatAgent(clientId, agentId)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(
                connection,
                request,
                core::Error{core::ErrorCode::GENERIC, e.what()}
            );
        }
    }

    void Server::attack(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

        try {
            const auto targetId = request.body.at("targetId").get<core::AgentId>();

            sendExpected(connection, request, m_game.attack(
                connection.getClientId(),
                agentId,
                targetId
            ));

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::broadcast(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

        try {
            const auto _message = request.body.at("message").get<std::string>();

            if (_message.empty()) {
                throwError(connection, request, core::Error{core::ErrorCode::INVALID_PAYLOAD});
                return;
            }

            if (_message.size() > MAX_MESSAGE_SIZE) {
                throwError(connection, request,core::Error{core::ErrorCode::MESSAGE_TOO_LONG});
                return;
            }

            sendExpected(connection, request, m_game.broadcast(
                connection.getClientId(),
                agentId,
                _message
            ));
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::ritual(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;

        try {
            sendExpected(
                connection,
                request,
                m_game.ritual(request.client_id, agentId)
            );

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::getHistory(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agent_id;
        try {
            const auto since = request.body.at("since").get<std::size_t>();
            sendExpected(
                connection,
                request,
                m_game.getHistory(agentId, since)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::getMatrix(
        Connection &connection,
        const Request &
    ) {
        std::unordered_map<core::ClientId, std::string> models{};
        {
            std::lock_guard lock(m_stateMutex);
            for (const auto &client: m_connections) {
                models.emplace(client->getClientId(), client->getModel());
            }
        }
        auto snapshot = m_game.getMatrix();
        for (auto &agent: snapshot.agents) {
            if (const auto it = models.find(agent.teamId); it != models.end()) {
                agent.model = it->second;
            }
        }
        connection.send(
            Protocol::encode(
                Protocol::ResponseType::OK,
                serialize(snapshot)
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
        const auto now = std::chrono::steady_clock::now();

        processDisconnections();
        m_game.tick(std::chrono::steady_clock::now());
        m_dispatcher.dispatch(m_game.drainEvents());

        while (true) {
            std::unique_lock lock(m_requestsMutex);
            if (m_requests.empty() || m_requests.top().first > now) {
                break;
            }

            auto [handler, request] = m_requests.top().second;
            m_requests.pop();
            lock.unlock();

            std::shared_ptr<Connection> connection;
            {
                std::lock_guard stateLock(m_stateMutex);
                const auto it = std::ranges::find_if(
                    m_connections,
                    [request](const auto& client) {
                        return client->getClientId() == request.client_id;
                    }
                );
                if (it != m_connections.end()) {
                    connection = *it;
                }

                if (connection) {
                    std::invoke(handler, this, *connection, request);
                }
            }
        }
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
        {Protocol::MessageType::DROP, {.handler = &Server::drop, .command = game::GameCommand::DROP}},
        {Protocol::MessageType::GET_HISTORY, {.handler = &Server::getHistory, .command = std::nullopt}},
    };

    std::expected<void, core::Error> Server::validateAgent(
        const core::AgentId agent_id,
        const core::ClientId client_id
    ) {
        if (m_game.getAgentClientId(agent_id) != client_id) {
            return std::unexpected(core::Error{core::ErrorCode::AGENT_NOT_FOUND, std::to_underlying(agent_id)});
        }

        return {};
    }

    Request Server::parseRequest(
        const Connection &connection,
        const Protocol::Frame &frame
    ) {
        auto data = nlohmann::json::parse(frame.payload);
        const bool hasRequestId = data.contains("requestId");

        return Request{
            .agent_id = getField<core::AgentId>("agentID", data),
            .client_id = connection.getClientId(),
            .request_id = hasRequestId
                ? std::optional{data.at("requestId").get<core::RequestId>()}
                : std::nullopt,
            .body = std::move(data)
        };
    }

    void Server::handleFrame(
        Connection &connection,
        const Protocol::Frame &frame
    ) {
        try {
            const auto it = m_routes.find(static_cast<Protocol::MessageType>(frame.type));

            if (it == m_routes.end()) {
                connection.send(Protocol::encode(
                    Protocol::ResponseType::KO,
                    "Unknown or unsupported message type"
                ));
                return;
            }
            const auto &[handler, command] = it->second;
            const auto request = parseRequest(connection, frame);

            if (command) {
                auto result = validateAgent(request.agent_id, request.client_id)
                    .and_then([&]() -> std::expected<void, core::Error> {
                        const auto cooldown = m_game.reserve(
                            request.client_id,
                            request.agent_id,
                            *command
                        );
                        if (!cooldown) {
                            return std::unexpected(core::Error{core::ErrorCode::GENERIC, "Cooldown progress"});
                        }
                        std::lock_guard lock(m_requestsMutex);
                        m_requests.emplace(*cooldown, RequestScheduleElement{
                            .handler = handler,
                            .payload = std::move(request)
                        });
                        return {};
                    });

                if (!result) {
                    throwError(connection, request, result.error());
                    return;
                }
                return;
            }
            std::invoke(handler, this, connection, request);

        } catch (const std::exception &e) {
            throwError(connection, Request{.agent_id = core::AgentId{0}, .client_id = core::ClientId{0}, .body = {}}, core::Error{core::ErrorCode::GENERIC, e.what()});
        }
    }

    void Server::disconnect(
        Connection &connection,
        const Request &message
    ) {
        const auto reason = message.body.at("reason").get<std::string>();
        std::println("Disconnecting reason: {}", reason);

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
