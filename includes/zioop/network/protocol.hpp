#pragma once

#include <nlohmann/json.hpp>

import std;

namespace network {

    inline constexpr std::uint32_t MaxLength = 4096;
    inline constexpr std::size_t HeaderSize = sizeof(std::uint16_t) + sizeof(std::uint32_t);

    class Protocol {
    public:

        struct Frame {
            std::uint16_t type;
            std::string payload;
        };

        enum class MessageType : std::uint16_t {
            Hello = 0,
            Move = 1,
            Look = 2,
            Take = 3,
            Drop = 4,
            Attack = 5,
            Broadcast = 6,
            Inventory = 7,
            Ritual = 8,
            Disconnect = 9,
            GetMatrix = 10,
            GetClients = 11,
            Invocation = 12,
            Give = 13,
            Heal = 14,
            GetHistory = 15,
        };

        enum class ResponseType : std::uint16_t {
            Ok,
            Ko,
            State,
            MatrixState,
            ClientsState,
            Event
        };

        struct DecodeResult {
            enum class Status {Complete, Incomplete, Invalid};
            Status status{Status::Incomplete};
            std::optional<Frame> frame;
        };

        struct ResponseHeader {
            ResponseType type;
            std::uint32_t length;
        };

        struct Response {
            ResponseHeader header;
            std::string payload;
        };

        static std::vector<std::byte> encode(
            MessageType type,
            const std::string &payload
        );

        static std::vector<std::byte> encode(
            ResponseType type,
            const nlohmann::json &payload
        );

        static DecodeResult decode(
            const std::vector<std::byte> &data
        );

    private:
        static std::vector<std::byte> encodeRaw(
            std::uint16_t type,
            const std::string &payload
        );
    };
}
