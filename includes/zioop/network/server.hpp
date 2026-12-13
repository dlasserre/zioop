#pragma once

#include "zioop/network/event_dispatcher.hpp"
#include "zioop/game/world.hpp"
#include "zioop/network/connection.hpp"
#include "zioop/network/protocol.hpp"

#include <winsock2.h>

import std;

namespace network {
    constexpr int MAX_MESSAGE_SIZE{255};

    struct Request {
        core::AgentId agentId{0};
        core::ClientId clientId{0};
        nlohmann::json body;
    };

    class Server {
    public:
        Server(
            std::string address,
            std::uint16_t port,
            game::Matrix& matrix
        );

        ~Server();

        Server(const Server &) = delete;

        Server &operator=(const Server &) = delete;

        Server(Server &&) = delete;

        Server &operator=(Server &&) = delete;

        void Start();

        void stop();

        void tick();

        std::expected<void, core::Error> validateAgent(
            core::AgentId agent_id,
            core::ClientId client_id
        );

        using Handler = void (Server::*)(
            Connection &,
            const Request &
        );

        struct Route {
            Handler handler{};
            std::optional<game::GameCommand> command;
        };
        static const std::unordered_map<Protocol::MessageType, Route> m_routes;

    private:


        void processDisconnections();

        void handleFrame(
            Connection &connection,
            const Protocol::Frame &frame
        );

        static Request parseRequest(
            const Connection &connection,
            const Protocol::Message &message
        );

        void handleMessage(
            Connection &connection,
            const Protocol::Message &message
        );

        void throwError(
            const Connection &connection,
            const core::AgentId &agentId,
            const core::Error &error
        );

        void broadcast(
            Connection &connection,
            const Request &request
        );

        void hello(
            Connection &connection,
            const Request &request
        );

        void move(
            Connection &connection,
            const Request &request
        );

        void getMatrix(
            Connection &connection,
            const Request &request
        );

        void lookingAt(
            Connection &connection,
            const Request &request
        );

        void take(
            Connection &connection,
            const Request &request
        );

        void give(
            Connection &connection,
            const Request &request
        );

        void disconnect(
            Connection &connection,
            const Request &message
        );

        void inventory(
            Connection &connection,
            const Request &request
        );

        void ritual(
            Connection &connection,
            const Request &request
        );

        void attack(
            Connection &connection,
            const Request &request
        );

        void invocation(
            Connection &connection,
            const Request &request
        );

        void heal(
            Connection &connection,
            const Request &request
        );

        void drop(
            Connection &connection,
            const Request &request
        );

        template <typename T>
        void sendExpected(
            Connection &connection,
            const core::AgentId agentId,
            std::expected<T, core::Error>&& result
        ) {
            if (!result) {
                throwError(connection, agentId, result.error());
            }
            if (std::is_void_v<T>) {
                connection.send(Protocol::encode(Protocol::ResponseType::OK, {}));
            } else {
                connection.send(Protocol::encode(Protocol::ResponseType::OK,serialize(*result)));
            }
        }

        std::mutex m_stateMutex;

        game::World m_game;
        std::atomic_bool m_running{false};

        std::string m_address;
        std::uint16_t m_port{};

        std::mutex m_disconnectionsMutex;
        std::queue<Connection *> m_disconnections;

        SOCKET m_socket{INVALID_SOCKET};

        std::size_t m_nextClientId{0};
        std::vector<std::shared_ptr<Connection> > m_connections;

        EventDispatcher m_dispatcher;
    };
}
