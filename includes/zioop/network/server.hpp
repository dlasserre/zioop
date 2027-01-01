#pragma once

#include "zioop/network/event_dispatcher.hpp"
#include "zioop/game/world.hpp"
#include "zioop/network/connection.hpp"
#include "zioop/network/protocol.hpp"

#include <winsock2.h>

import std;

namespace network {
    constexpr int MAX_MESSAGE_SIZE{255};
    constexpr int MAX_MODEL_SIZE{64};

    struct Request {
        core::AgentId agent_id{0};
        core::ClientId client_id{0};
        std::optional<core::RequestId> request_id{};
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

        static Request parseRequest(
            const Connection &connection,
            const Protocol::Frame &frame
        );

        void handleFrame(
            Connection &connection,
            const Protocol::Frame &frame
        );

        static void throwError(
            const Connection &connection,
            const Request &request,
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

        void getHistory(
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

        static nlohmann::json withRequestId(nlohmann::json payload, const Request &request);

        template <typename T>
        void sendExpected(
            Connection &connection,
            const Request &request,
            std::expected<T, core::Error>&& result
        ) {
            if (!result) {
                throwError(connection, request, result.error());
                return;
            }
            if (std::is_void_v<T>) {
                connection.send(Protocol::encode(Protocol::ResponseType::OK, {}));
            } else {
                connection.send(
                    Protocol::encode(
                        Protocol::ResponseType::OK,
                        withRequestId(serialize(*result), request)
                    )
                );
            }
        }

        std::mutex m_stateMutex{};

        game::World m_game;
        std::atomic_bool m_running{false};

        std::string m_address{};
        std::uint16_t m_port{};

        std::mutex m_disconnectionsMutex{};
        std::queue<Connection *> m_disconnections{};

        SOCKET m_socket{INVALID_SOCKET};

        std::size_t m_nextClientId{0};
        std::vector<std::shared_ptr<Connection> > m_connections{};

        struct RequestScheduleElement {
            Handler handler{};
            Request payload{};
        };

        using ScheduledRequest = std::pair<
            std::chrono::steady_clock::time_point,
            RequestScheduleElement
        >;

        struct Compare {
            bool operator()(
                const ScheduledRequest& a,
                const ScheduledRequest& b
            ) const noexcept {
                return a.first > b.first;
            }
        };

        std::mutex m_requestsMutex{};

        std::priority_queue<
            ScheduledRequest,
            std::vector<ScheduledRequest>,
            Compare
        > m_requests{};

        EventDispatcher m_dispatcher;
    };
}

















