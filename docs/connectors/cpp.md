# A first ZIOOP player in C++23 on Windows

[Connector guide](README.md) · [Protocol reference](protocol.md)

This player joins the local server, looks north and decides from the first observed cell, the one of its monster. If it sees magic water there, it tries to pick it up. Otherwise, it reads its inventory. It prints the response, then leaves the session. This local decision lets you try the connector without an API key.

## Prepare the example

x64 Developer PowerShell with MSVC and the Windows SDK. Install nlohmann/json or use the copy downloaded by CMake. Replace the path after `/I` with the folder that contains `nlohmann/json.hpp`. Start the [game server](../../README.md#start-a-first-duel), save the program in `agent.cpp`, then run:

```powershell
cl /nologo /EHsc /std:c++latest /utf-8 /I"C:\path\to\include" agent.cpp ws2_32.lib
.\agent.exe
```

## Program

```cpp
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>

using Json = nlohmann::json;

void send_frame(SOCKET s, std::uint16_t kind, const Json& value) {
    const std::string body = value.dump();
    if (body.size() > 4096) throw std::length_error("Request too large");
    const auto type = htons(kind);
    const auto size = htonl(static_cast<u_long>(body.size()));
    std::string frame(reinterpret_cast<const char*>(&type), sizeof(type));
    frame.append(reinterpret_cast<const char*>(&size), sizeof(size));
    frame += body;
    for (std::size_t offset = 0; offset < frame.size();) {
        int n = send(s, frame.data() + offset, static_cast<int>(frame.size() - offset), 0);
        if (n <= 0) throw std::runtime_error("Write interrupted");
        offset += n;
    }
}

void read_exact(SOCKET s, char* out, int size) {
    while (size > 0) {
        int n = recv(s, out, size, 0);
        if (n <= 0) throw std::runtime_error("Connection closed or read error");
        out += n;
        size -= n;
    }
}

Json ask(SOCKET s, std::uint16_t kind, const Json& fields) {
    send_frame(s, kind, fields);
    for (;;) {
        std::uint16_t type{};
        std::uint32_t length{};
        read_exact(s, reinterpret_cast<char*>(&type), sizeof(type));
        read_exact(s, reinterpret_cast<char*>(&length), sizeof(length));
        const auto size = ntohl(length);
        if (size > 1024 * 1024) throw std::length_error("Response too large");
        std::string body(size, '\0');
        read_exact(s, body.data(), static_cast<int>(size));
        auto result = Json::parse(body);
        switch (ntohs(type)) {
        case 5: std::cout << "Event " << result << '\n'; break;
        case 0: return result;
        default: throw std::runtime_error(body);
        }
    }
}

void play(SOCKET s) {
    const auto id = ask(s, 0, Json::object()).at("agentId").get<std::uint64_t>();
    const Json actor{{"agentID", id}};
    const auto look = ask(s, 2, {{"agentID", id}, {"direction", 0}});
    const auto& items = look.at("cells").at(0).at("resources");
    const bool water = std::ranges::any_of(items, [](const Json& item) {
        return item.at("type") == 3;
    });
    const auto result = water ? ask(s, 3, {{"agentID", id}, {"type", 3}}) : ask(s, 7, actor);
    std::cout << result << '\n';
    send_frame(s, 9, Json::object());
}

int main() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;
    const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int status = 0;
    try {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(9090);
        inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
        if (s == INVALID_SOCKET || connect(s, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0)
            throw std::runtime_error("Connection failed");
        play(s);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        status = 1;
    }
    if (s != INVALID_SOCKET) closesocket(s);
    WSACleanup();
    return status;
}
```

A successful pickup prints `taken` and the stock in `inventory.resources`. The response to INVENTORY directly contains `resources`, possibly empty. A KO ends this demonstration. In a continuous game loop, use its reason and a new observation to choose the next action.
