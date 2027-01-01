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
                case std::to_underlying(core::Type::Apple):
                case std::to_underlying(core::Type::Cake):
                case std::to_underlying(core::Type::Meat):
                case std::to_underlying(core::Type::MagicWater):
                    return static_cast<core::Type>(value);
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
            Protocol::ResponseType::Ko,
            withRequestId(
                serialize(core::Result{
                    .agentId = request.agentId,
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
        if (request.requestId) payload["requestId"] = *request.requestId;
        return payload;
    }

    void Server::hello(
        Connection &connection,
        const Request &request
    ) {
        try {
            auto model = request.body.value("model", std::string{});
            if (model.size() > MaxModelSize) {
                throwError(connection, request, core::Error{core::ErrorCode::Generic, "Model name too long"});
                return;
            }
            {
                std::lock_guard lock(m_stateMutex);
                connection.setModel(model);
            }

            sendExpected(
                connection,
                request,
                m_game.initClient(request.clientId)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
        }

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
                request,
                m_game.move(request.clientId, agentId, direction)
            );
        } catch (const nlohmann::json::exception &) {
            throwError(connection, request, core::Error{core::ErrorCode::InvalidPayload});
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
                request,
                m_game.look(request.clientId, agentId, direction)
            );
        } catch (const nlohmann::json::exception &) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, "An error occurred"});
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
                        core::ErrorCode::Generic,
                        "An error occurred."
                    }
                ))
                .and_then([&](auto type) {
                    return m_game.take(request.clientId, agentId, type);
                });

            sendExpected(connection, request, std::move(result));
        } catch (const nlohmann::json::exception &) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, "An error occurred"});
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
                        core::ErrorCode::Generic,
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

            sendExpected(connection, request, std::move(result));

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
        }
    }

    void Server::inventory(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;
        const auto clientId = request.clientId;

        try {
            sendExpected(connection, request,m_game.inventory(
                clientId,
                agentId
            ));
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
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
                request,
                m_game.heal(request.clientId, agentId)
            );
        } catch (nlohmann::json::exception &e) {
            throwError(
                connection,
                request,
                core::Error{core::ErrorCode::Generic, e.what()}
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
                throwError(connection, request, core::Error{core::ErrorCode::InvalidPayload});
                return;
            }
            std::vector<core::InventoryResource> list{};
            list.reserve(resources.size());
            for (const auto& resource: resources) {
                const auto& rawType = resource.at("type");
                const auto& rawQuantity = resource.at("quantity");

                if (!rawQuantity.is_number_integer()) {
                    throwError(connection, request, core::Error{core::ErrorCode::InvalidQuantity, rawQuantity.dump()});
                    return;
                }

                if (!rawType.is_number_integer()) {
                    throwError(connection, request, core::Error{core::ErrorCode::InvalidResource, rawType.dump()});
                    return;
                }

                const auto quantity = rawQuantity.get<std::int64_t>();
                const auto type = parseResourceType(rawType.get<std::int64_t>());

                if (!type) {
                    throwError(connection, request, core::Error{core::ErrorCode::InvalidResource, rawType.dump()});
                    return;
                }

                if (quantity <= 0) {
                    throwError(connection, request, core::Error{core::ErrorCode::InvalidQuantity, quantity});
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
                core::Error{core::ErrorCode::Generic, e.what()}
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
                request,
                m_game.instantiateAgent(clientId, agentId)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(
                connection,
                request,
                core::Error{core::ErrorCode::Generic, e.what()}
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

            sendExpected(connection, request, m_game.attack(
                connection.getClientId(),
                agentId,
                targetId
            ));

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
        }
    }

    void Server::broadcast(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;

        try {
            const auto message = request.body.at("message").get<std::string>();

            if (message.empty()) {
                throwError(connection, request, core::Error{core::ErrorCode::InvalidPayload});
                return;
            }

            if (message.size() > MaxMessageSize) {
                throwError(connection, request,core::Error{core::ErrorCode::MessageTooLong});
                return;
            }

            sendExpected(connection, request, m_game.broadcast(
                connection.getClientId(),
                agentId,
                message
            ));
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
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
                request,
                m_game.ritual(request.clientId, agentId)
            );

        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
        }
    }

    void Server::getHistory(
        Connection &connection,
        const Request &request
    ) {
        const auto agentId = request.agentId;
        try {
            const auto since = request.body.at("since").get<std::size_t>();
            sendExpected(
                connection,
                request,
                m_game.getHistory(agentId, since)
            );
        } catch (const nlohmann::json::exception &e) {
            throwError(connection, request, core::Error{core::ErrorCode::Generic, e.what()});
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
                Protocol::ResponseType::Ok,
                serialize(snapshot)
            )
        );
    }

    void Server::start() {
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
                        return client->getClientId() == request.clientId;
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
        {Protocol::MessageType::Hello, {.handler = &Server::hello, .command = std::nullopt}},
        {Protocol::MessageType::Move, {.handler = &Server::move, .command = game::GameCommand::Move}},
        {Protocol::MessageType::GetMatrix, {.handler = &Server::getMatrix, .command = std::nullopt}},
        {Protocol::MessageType::Disconnect, {.handler = &Server::disconnect, .command = std::nullopt}},
        {Protocol::MessageType::Look, {.handler = &Server::lookingAt, .command = game::GameCommand::Look}},
        {Protocol::MessageType::Take, {.handler = &Server::take, .command = game::GameCommand::Take}},
        {Protocol::MessageType::Inventory, {.handler = &Server::inventory, .command = game::GameCommand::Inventory}},
        {Protocol::MessageType::Ritual, {.handler = &Server::ritual, .command = game::GameCommand::Ritual}},
        {Protocol::MessageType::Attack, {.handler = &Server::attack, .command = game::GameCommand::Attack}},
        {Protocol::MessageType::Invocation, {.handler = &Server::invocation, .command = game::GameCommand::Invocation}},
        {Protocol::MessageType::Broadcast, {.handler = &Server::broadcast, .command = game::GameCommand::Broadcast}},
        {Protocol::MessageType::Give, {.handler = &Server::give, .command = game::GameCommand::Give}},
        {Protocol::MessageType::Heal, {.handler = &Server::heal, .command = game::GameCommand::Heal}},
        {Protocol::MessageType::Drop, {.handler = &Server::drop, .command = game::GameCommand::Drop}},
        {Protocol::MessageType::GetHistory, {.handler = &Server::getHistory, .command = std::nullopt}},
    };

    std::expected<void, core::Error> Server::validateAgent(
        const core::AgentId agentId,
        const core::ClientId clientId
    ) {
        if (m_game.getAgentClientId(agentId) != clientId) {
            return std::unexpected(core::Error{core::ErrorCode::AgentNotFound, std::to_underlying(agentId)});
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
            .agentId = getField<core::AgentId>("agentID", data),
            .clientId = connection.getClientId(),
            .requestId = hasRequestId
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
                    Protocol::ResponseType::Ko,
                    "Unknown or unsupported message type"
                ));
                return;
            }
            const auto &[handler, command] = it->second;
            const auto request = parseRequest(connection, frame);

            if (command) {
                auto result = validateAgent(request.agentId, request.clientId)
                    .and_then([&]() -> std::expected<void, core::Error> {
                        const auto cooldown = m_game.reserve(
                            request.clientId,
                            request.agentId,
                            *command
                        );
                        if (!cooldown) {
                            return std::unexpected(core::Error{core::ErrorCode::Generic, "Cooldown progress"});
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
            throwError(connection, Request{.agentId = core::AgentId{0}, .clientId = core::ClientId{0}, .body = {}}, core::Error{core::ErrorCode::Generic, e.what()});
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
