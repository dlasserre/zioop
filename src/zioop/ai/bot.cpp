#include <nlohmann/json.hpp>
#include "zioop/ai/bot.hpp"

import std;
import zioop.network.utils;


namespace ai {

    Bot::Bot(
        std::string ip,
        const std::uint16_t port
    ) : m_ip(std::move(ip)), m_port(port) {
        WSADATA wsaData{};

        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            throw std::runtime_error("Unable to initialize WSAStartup");
        }

        m_socket = socket(
            AF_INET,
            SOCK_STREAM,
            IPPROTO_TCP
        );

        if (m_socket == INVALID_SOCKET) {
            WSACleanup();
            throw std::runtime_error("Unable to initialize socket");
        }
    }

    void Bot::inventory(const std::size_t agentId) {
        nlohmann::json payload = {
            {"agentID", agentId},
        };

        std::println("[{}] Asking inventory...", agentId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::INVENTORY,
            std::move(payload)
        );
    }

    void Bot::take(const std::size_t agentId, int type) {
        nlohmann::json takePayload = {
            {"agentID", agentId},
            {"type", type}
        };

        std::println("[{}] Taking resource: {}", agentId, type);

        sendDecision(
            agentId,
            network::Protocol::MessageType::TAKE,
            std::move(takePayload)
        );
    }

    void Bot::ritual(const std::size_t agentId) {
        sendDecision(
            agentId,
            network::Protocol::MessageType::RITUAL,
            {{"agentID", agentId}}
        );
    }

    void Bot::invocation(const std::size_t agentId) {
        std::println("[{}] Invoking a new agent...", agentId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::INVOCATION,
            {{"agentID", agentId}}
        );
    }

    void Bot::attack(const std::size_t agentId, const std::size_t targetId) {
        std::println("[{}] Attacking agent {}", agentId, targetId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::ATTACK,
            {{"agentID", agentId}, {"targetId", targetId}}
        );
    }

    void Bot::give(const std::size_t agentId, const std::size_t targetId, const int type) {
        std::println("[{}] Giving type {} to agent {}", agentId, type, targetId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::GIVE,
            {{"agentID", agentId}, {"target", targetId}, {"type", type}}
        );
    }

    void Bot::heal(const std::size_t agentId) {
        std::println("[{}] Healing with magic water...", agentId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::HEAL,
            {{"agentID", agentId}}
        );
    }

    bool Bot::isOwnAgent(const std::size_t agentId) {
        std::lock_guard lock(m_stateMutex);
        return m_history.contains(agentId);
    }

    void Bot::broadcast(const std::size_t agentId, const std::string &message) {
        std::println("[{}] Saying: {}", agentId, message);

        sendDecision(
            agentId,
            network::Protocol::MessageType::BROADCAST,
            {{"agentID", agentId}, {"message", message}}
        );
    }

    std::optional<Bot::Heard> Bot::takeHeard(const std::size_t agentId) {
        std::lock_guard lock(m_stateMutex);

        const auto it = m_heard.find(agentId);
        if (it == m_heard.end()) {
            return std::nullopt;
        }

        auto heard = std::move(it->second);
        m_heard.erase(it);
        return heard;
    }

    void Bot::waitForRitual(const std::size_t agentId) {
        std::lock_guard lock(m_stateMutex);
        if (const auto event = m_ritualEvents.find(agentId); event != m_ritualEvents.end()) {
            const auto payload = event->second;
            m_ritualEvents.erase(event);
            enqueue({
                agentId,
                {
                    {network::Protocol::ResponseType::OK, static_cast<std::uint32_t>(payload.size())},
                    payload
                }
            });
            return;
        }
        std::println("[{}] Waiting for the ritual to end...", agentId);
        m_waiting.insert(agentId);
    }

    std::optional<std::string> Bot::takeRitualEvent(const std::size_t agentId) {
        std::lock_guard lock(m_stateMutex);
        const auto event = m_ritualEvents.find(agentId);
        if (event == m_ritualEvents.end()) {
            return std::nullopt;
        }
        auto payload = std::move(event->second);
        m_ritualEvents.erase(event);
        return payload;
    }

    std::vector<int> Bot::takeRotten(const std::size_t agentId) {
        std::lock_guard lock(m_stateMutex);
        const auto rotten = m_rotten.find(agentId);
        if (rotten == m_rotten.end()) {
            return {};
        }
        auto lost = std::move(rotten->second);
        m_rotten.erase(rotten);
        return lost;
    }

    std::optional<int> Bot::takeDamage(const std::size_t agentId) {
        std::lock_guard lock(m_stateMutex);
        const auto damage = m_damage.find(agentId);
        if (damage == m_damage.end()) {
            return std::nullopt;
        }
        const int health = damage->second;
        m_damage.erase(damage);
        return health;
    }

    bool Bot::isDead(const std::size_t agentId) const {
        std::lock_guard lock(m_stateMutex);
        return m_dead.contains(agentId);
    }

    void Bot::resumeAfterRitual(const std::size_t agentId, const std::string &payload) {
        std::println("[{}] Ritual completed: {}", agentId, payload);

        {
            std::lock_guard lock(m_stateMutex);
            const auto history = m_history.find(agentId);
            const auto pending = std::ranges::find(m_pending, agentId);
            const bool waiting = m_waiting.erase(agentId) > 0;
            const bool unanswered = history != m_history.end() && !history->second.empty() &&
                                    history->second.back().command == network::Protocol::MessageType::RITUAL &&
                                    pending != m_pending.end();

            if (unanswered) {
                m_pending.erase(pending);
            } else if (!waiting) {
                m_ritualEvents.insert_or_assign(agentId, payload);
                return;
            }
        }

        enqueue({
            agentId,
            {
                {network::Protocol::ResponseType::OK, static_cast<std::uint32_t>(payload.size())},
                payload
            }
        });
    }

    void Bot::listen(const std::string &payload) {
        const auto event = nlohmann::json::parse(payload, nullptr, false);
        if (!event.is_object()) {
            std::println(std::cerr, "Invalid event: {}", payload);
            return;
        }

        const auto agent = event.find("agentId");
        const auto message = event.find("message");

        if (event.value("type", std::string{}) == "Ritual" &&
            agent != event.end() && agent->is_number_unsigned()) {
            resumeAfterRitual(agent->get<std::size_t>(), payload);
            return;
        }
        if (event.value("type", std::string{}) == "RottenResources" &&
            agent != event.end() && agent->is_number_unsigned()) {
            const auto agentId = agent->get<std::size_t>();
            std::vector<int> lost;
            if (const auto resources = event.find("resources");
                resources != event.end() && resources->is_array()) {
                lost = *resources
                    | std::views::filter([](const auto &resource) { return resource.is_number_integer(); })
                    | std::views::transform([](const auto &resource) { return resource.template get<int>(); })
                    | std::ranges::to<std::vector>();
            }
            std::println("[{}] Lost {} rotten resource(s)", agentId, lost.size());
            std::lock_guard lock(m_stateMutex);
            auto &pending = m_rotten[agentId];
            pending.insert(pending.end(), lost.begin(), lost.end());
            return;
        }
        if (event.value("type", std::string{}) == "Died" &&
            agent != event.end() && agent->is_number_unsigned()) {
            const auto agentId = agent->get<std::size_t>();
            std::println("[{}] Agent dead", agentId);
            std::lock_guard lock(m_stateMutex);
            m_dead.insert(agentId);
            return;
        }
        if (const auto health = event.find("health");
            event.value("type", std::string{}) == "Damage" &&
            agent != event.end() && agent->is_number_unsigned() &&
            health != event.end() && health->is_number_unsigned()) {
            const auto agentId = agent->get<std::size_t>();
            std::println("[{}] Hit, {} HP left", agentId, health->get<int>());
            std::lock_guard lock(m_stateMutex);
            m_damage.insert_or_assign(agentId, health->get<int>());
            return;
        }
        if (agent == event.end() || !agent->is_number_unsigned() ||
            message == event.end() || !message->is_string()) {
            std::println("[event] {}", payload);
            return;
        }

        Heard heard{.message = message->get<std::string>()};

        if (const auto speaker = event.find("speakerId");
            speaker != event.end() && speaker->is_number_unsigned()) {
            heard.speakerId = speaker->get<std::size_t>();
        }

        if (const auto direction = event.find("direction");
            direction != event.end() && direction->is_number_unsigned()) {
            const auto value = direction->get<std::uint16_t>();
            if (const auto found = std::ranges::find(directions, value, [](const auto candidate) {
                    return std::to_underlying(candidate);
                });
                found != std::ranges::end(directions)) {
                heard.direction = *found;
            }
        }

        const auto agentId = agent->get<std::size_t>();
        std::println(
            "[{}] Heard{}{}: {}",
            agentId,
            heard.speakerId
                .transform([](const auto id) { return std::format(" from {}", id); })
                .value_or(""),
            heard.direction
                .transform([](const auto dir) { return std::format(" (direction {})", std::to_underlying(dir)); })
                .value_or(" (same cell)"),
            heard.message
        );

        std::lock_guard lock(m_stateMutex);
        m_heard.insert_or_assign(agentId, std::move(heard));
    }

    void Bot::look(const std::size_t agentId, core::Direction direction) {
        nlohmann::json payload = {
            {"agentID", agentId},
            {"direction", std::to_underlying(direction)}
        };

        std::println("[{}] Looking...", agentId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::LOOK,
            std::move(payload)
        );
    }

    void Bot::move(const std::size_t agentId, core::Direction direction) {
        nlohmann::json payload = {
            {"agentID", agentId},
            {"direction", std::to_underlying(direction)}
        };

        std::println("[{}] Moving...", agentId);

        sendDecision(
            agentId,
            network::Protocol::MessageType::MOVE,
            std::move(payload)
        );
    }

    void Bot::receiveExactly(
        char *buffer,
        const int size)
    const {
        int totalReceived = 0;

        while (totalReceived < size) {
            const int received = recv(
                m_socket,
                buffer + totalReceived,
                size - totalReceived,
                0
            );

            if (received == SOCKET_ERROR) {
                throw std::runtime_error(
                    "recv() failed: " + std::to_string(WSAGetLastError())
                );
            }

            if (received == 0) {
                throw std::runtime_error(
                    "Server disconnected before the complete response"
                );
            }

            totalReceived += received;
        }
    }

    void Bot::sendDecision(
        const std::size_t agentId,
        const network::Protocol::MessageType command,
        nlohmann::json payload
    ) {
        {
            std::lock_guard lock(m_stateMutex);
            auto &history = m_history[agentId];

            history.push_back({
                .id = history.empty() ? 1 : history.back().id + 1,
                .command = command,
                .parameters = payload,
                .response = std::nullopt,
                .reason = ""
            });
            m_pending.push_back(agentId);
        }

        sendCommand(
            command,
            payload.dump()
        );
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    void Bot::sendCommand(
        const network::Protocol::MessageType messageType,
        const std::string &payload
    ) const {
        std::size_t totalSent = 0;
        const auto message = network::Protocol::encode(
            messageType,
            payload
        );

        while (totalSent < message.size()) {
            const int sent = send(
                m_socket,
                reinterpret_cast<const char *>(message.data() + totalSent),
                static_cast<int>(message.size() - totalSent),
                0
            );

            if (sent == SOCKET_ERROR) {
                throw std::runtime_error(
                    "send() failed: " + std::to_string(WSAGetLastError())
                );
            }

            if (sent == 0) {
                throw std::runtime_error("send() made no progress");
            }

            totalSent += static_cast<std::size_t>(sent);
        }
    }

    std::optional<Bot::Decision> Bot::getPreviously(const std::size_t agentId) {
        std::lock_guard<std::mutex> lock(m_stateMutex);

        const auto it = m_history.find(agentId);
        if (it == m_history.end() || it->second.empty()) {
            return std::nullopt;
        }

        return it->second.back();
    }

    void Bot::route(network::Protocol::Response response) {
        using MessageType = network::Protocol::MessageType;

        const auto payload = nlohmann::json::parse(
            response.payload, nullptr, false
        );

        const auto readId = [&payload](const char *key) -> std::optional<std::size_t> {
            if (!payload.is_object()) {
                return std::nullopt;
            }
            const auto field = payload.find(key);
            if (field == payload.end() || !field->is_number_unsigned()) {
                return std::nullopt;
            }
            return field->get<std::size_t>();
        };

        const auto payloadAgent = readId("agentId");
        const auto spawnedAgent = readId("spawnedAgentId");

        std::size_t agentId = 0;
        std::optional<std::size_t> spawned;

        {
            std::lock_guard<std::mutex> lock(m_stateMutex);

            const auto lastCommand = [this](const std::size_t id) {
                const auto it = m_history.find(id);
                return it == m_history.end() || it->second.empty()
                    ? std::optional<MessageType>{}
                    : std::optional<MessageType>{it->second.back().command};
            };

            auto pending = m_pending.end();
            if (payloadAgent) {
                pending = std::ranges::find(m_pending, *payloadAgent);
            } else if (!m_pending.empty()) {
                pending = m_pending.begin();
            }

            if (pending != m_pending.end()) {
                agentId = *pending;
                m_pending.erase(pending);
            } else if (payloadAgent) {
                agentId = *payloadAgent;
            } else {
                std::println(std::cerr, "Unattributed response dropped");
                return;
            }

            if (
                spawnedAgent &&
                response.header.type == network::Protocol::ResponseType::OK &&
                lastCommand(agentId) == MessageType::INVOCATION &&
                !m_history.contains(*spawnedAgent)
            ) {
                m_history.try_emplace(*spawnedAgent);
                spawned = spawnedAgent;
                std::println("[{}] Invoked agent {}", agentId, *spawnedAgent);
            }
        }

        if (spawned) {
            enqueue({*spawned, response});
        }
        enqueue({agentId, std::move(response)});
    }

    network::Protocol::Response Bot::receiveResponse() const {
        using Protocol = network::Protocol;

        constexpr std::uint32_t MaxPayloadSize = 1024 * 1024;

        while (true) {
            std::uint16_t networkType{};
            std::uint32_t networkLength{};

            receiveExactly(
                reinterpret_cast<char *>(&networkType),
                static_cast<int>(sizeof(networkType))
            );
            receiveExactly(
                reinterpret_cast<char *>(&networkLength),
                static_cast<int>(sizeof(networkLength))
            );

            const auto type = static_cast<Protocol::ResponseType>(network::toHost(networkType));
            const auto length = network::toHost(networkLength);

            if (length > MaxPayloadSize) {
                throw std::runtime_error("Response payload too large");
            }

            std::string payload(length, '\0');
            receiveExactly(payload.data(), static_cast<int>(payload.size()));

            if (type != Protocol::ResponseType::EVENT &&
                type != Protocol::ResponseType::OK &&
                type != Protocol::ResponseType::KO) {
                throw std::runtime_error("Unexpected response type");
            }

            return {{type, length}, std::move(payload)};
        }
    }

    void Bot::enqueue(Incoming incoming) {
        std::lock_guard<std::mutex> lock(this->m_mutex);
        m_queue.push(std::move(incoming));
        m_responseAvailable.notify_one();
    }

    void Bot::run(const std::atomic_bool &stopRequested) {
        std::thread thinkThread([this, &stopRequested] {
            while (true) {
                std::optional<Incoming> incoming;
                {
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_responseAvailable.wait(lock, [this, &stopRequested] {
                        return m_thinkStopped || stopRequested || !m_queue.empty();
                    });
                    if (m_thinkStopped || stopRequested) {
                        break;
                    }
                    incoming = std::move(m_queue.front());
                    m_queue.pop();
                }
                if (isDead(incoming->agentId)) {
                    continue;
                }
                try {
                    std::println("[{}] {}", incoming->agentId, incoming->response.payload);
                    think(incoming->agentId, incoming->response);
                } catch (const std::exception &e) {
                    std::println(std::cerr, "think() failed: {}", e.what());
                }
            }
        });

        try {
            this->connect();
            sendCommand(
                network::Protocol::MessageType::HELLO,
                nlohmann::json::object().dump()
            );

            network::Protocol::Response response = receiveResponse();
            while (response.header.type == network::Protocol::ResponseType::EVENT) {
                listen(response.payload);
                response = receiveResponse();
            }
            if (response.header.type != network::Protocol::ResponseType::OK) {
                throw std::runtime_error(response.payload);
            }
            const auto data = nlohmann::json::parse(response.payload);
            const auto agentId = data.at("agentId").get<std::size_t>();
            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_history.try_emplace(agentId);
            }
            enqueue({agentId, std::move(response)});

            while (!stopRequested) {
                // recv() ne voit pas Ctrl+C : on n'y entre que si des données attendent.
                fd_set readable;
                FD_ZERO(&readable);
                FD_SET(m_socket, &readable);
                const timeval timeout{.tv_sec = 0, .tv_usec = 200'000};
                const int ready = select(0, &readable, nullptr, nullptr, &timeout);
                if (ready == SOCKET_ERROR) {
                    throw std::runtime_error("select() failed: " + std::to_string(WSAGetLastError()));
                }
                if (ready == 0) {
                    continue;
                }

                auto incoming = receiveResponse();
                if (incoming.header.type == network::Protocol::ResponseType::EVENT) {
                    listen(incoming.payload);
                    continue;
                }
                route(std::move(incoming));
            }

            disconnect();
        } catch (const std::exception &e) {
            std::println(std::cerr, "{}", e.what());
            disconnect();
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_thinkStopped = true;
        }
        m_responseAvailable.notify_all();

        if (thinkThread.joinable()) {
            thinkThread.join();
        }
    }

    void Bot::connect() const {
        sockaddr_in serverAddress{};
        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = network::toNetwork(m_port);

        inet_pton(
            AF_INET,
            m_ip.c_str(),
            &serverAddress.sin_addr
        );

        if (
            ::connect(
                m_socket,
                reinterpret_cast<sockaddr *>(&serverAddress),
                sizeof(serverAddress)
            ) == SOCKET_ERROR
        ) {
            closesocket(m_socket);
            WSACleanup();
            throw std::runtime_error("Unable to connect to server");
        }
    }

    void Bot::disconnect() {
        if (m_socket == INVALID_SOCKET) {
            return;
        }

        try {
            sendCommand(
                network::Protocol::MessageType::DISCONNECT,
                nlohmann::json{{"reason", "Bye"}}.dump()
            );
        } catch (...) {
            closesocket(m_socket);
            m_socket = INVALID_SOCKET;
            throw;
        }

        shutdown(m_socket, SD_SEND);
        closesocket(m_socket);
        m_socket = INVALID_SOCKET;
    }

    Bot::~Bot() {
        disconnect();
    }
}
