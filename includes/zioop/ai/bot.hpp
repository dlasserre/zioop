#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>
#include <nlohmann/json.hpp>

#include "zioop/network/protocol.hpp"

import std;
import zioop.core.types;

namespace ai {
    class Bot {
    public:
        Bot(std::string ip, std::uint16_t port);

        virtual ~Bot();

        void run(const std::atomic_bool &stopRequested);

    protected:

        const std::array<core::Direction, 4> m_directions{
            core::Direction::North,
            core::Direction::South,
            core::Direction::East,
            core::Direction::West
        };

        struct Decision {
            std::size_t id{0};

            network::Protocol::MessageType command;
            nlohmann::json parameters;

            std::optional<network::Protocol::Response> response;

            std::string reason;
        };

        [[nodiscard]]
        virtual std::string_view getName() const = 0;

        virtual void think(
            std::size_t agentId,
            const network::Protocol::Response& response
        ) = 0;

        virtual void move(std::size_t agentId, core::Direction direction) final;
        virtual void inventory(std::size_t agentId) final;
        virtual void look(std::size_t agentId, core::Direction direction) final;
        virtual void take(std::size_t agentId, int type) final;
        virtual void ritual(std::size_t agentId) final;
        virtual void invocation(std::size_t agentId) final;
        virtual void broadcast(std::size_t agentId, const std::string &message) final;
        virtual void attack(std::size_t agentId, std::size_t targetId) final;
        virtual void give(std::size_t agentId, std::size_t targetId, int type) final;
        virtual void heal(std::size_t agentId) final;

        [[nodiscard]]
        virtual bool isOwnAgent(std::size_t agentId) final;

        [[nodiscard]]
        virtual std::optional<Decision> getPreviously(std::size_t agentId) final;

        struct Heard {
            std::optional<std::size_t> speakerId;
            std::string message;
            std::optional<core::Direction> direction;
        };

        [[nodiscard]]
        virtual std::optional<Heard> takeHeard(std::size_t agentId) final;

        virtual void waitForRitual(std::size_t agentId) final;

        [[nodiscard]]
        virtual std::optional<std::string> takeRitualEvent(std::size_t agentId) final;

        [[nodiscard]]
        virtual std::vector<int> takeRotten(std::size_t agentId) final;

        [[nodiscard]]
        virtual std::optional<int> takeDamage(std::size_t agentId) final;

        [[nodiscard]]
        virtual bool isDead(std::size_t agentId) const final;

    private:

        void listen(const std::string &payload);

        void resumeAfterRitual(std::size_t agentId, const std::string &payload);

        std::unordered_map<std::size_t, Heard> m_heard{};
        std::unordered_set<std::size_t> m_waiting{};
        std::unordered_map<std::size_t, std::string> m_ritualEvents{};
        std::unordered_map<std::size_t, std::vector<int>> m_rotten{};
        std::unordered_map<std::size_t, int> m_damage{};
        std::unordered_set<std::size_t> m_dead{};

        struct Incoming {
            std::size_t agentId;
            network::Protocol::Response response;
        };

        void sendDecision(
            std::size_t agentId,
            network::Protocol::MessageType command,
            nlohmann::json payload
        );

        void route(network::Protocol::Response response);

        void sendCommand(
            network::Protocol::MessageType messageType,
            const std::string &payload
        ) const;

        void connect() const;
        void disconnect();
        void enqueue(Incoming incoming);
        void receiveExactly(char *buffer, int size) const;
        [[nodiscard]] network::Protocol::Response receiveResponse() const;

        SOCKET m_socket{INVALID_SOCKET};

        std::string m_ip;
        std::uint16_t m_port;
        std::queue<Incoming> m_queue;
        std::mutex m_mutex{};
        bool m_thinkStopped{false};
        std::condition_variable m_responseAvailable;
        mutable std::mutex m_stateMutex{};
        std::unordered_map<std::size_t, std::deque<Decision>> m_history{};
        std::deque<std::size_t> m_pending{};
    };
}
