# Un premier joueur ZIOOP en C++23 sous Windows

[Guide des connecteurs](README.md) · [Référence du protocole](protocole.md)

Ce joueur rejoint le serveur local, regarde au nord et décide à partir de la première case observée, celle de son monstre. S’il y voit une eau magique, il tente de la ramasser. Sinon, il consulte son inventaire. Il affiche la réponse puis quitte la session. Cette décision locale permet d’essayer le connecteur sans clé API.

## Préparer l’exemple

Developer PowerShell x64 avec MSVC et le SDK Windows. Installer nlohmann/json ou utiliser sa copie téléchargée par CMake. Remplacer le chemin après `/I` par le dossier qui contient `nlohmann/json.hpp`. Démarrer le [serveur de jeu](../../README.md#lancer-un-premier-duel), enregistrer le programme dans `agent.cpp` puis exécuter :

```powershell
cl /nologo /EHsc /std:c++latest /utf-8 /I"C:\chemin\vers\include" agent.cpp ws2_32.lib
.\agent.exe
```

## Programme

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
    if (body.size() > 4096) throw std::length_error("Requête trop grande");
    const auto type = htons(kind);
    const auto size = htonl(static_cast<u_long>(body.size()));
    std::string frame(reinterpret_cast<const char*>(&type), sizeof(type));
    frame.append(reinterpret_cast<const char*>(&size), sizeof(size));
    frame += body;
    for (std::size_t offset = 0; offset < frame.size();) {
        int n = send(s, frame.data() + offset, static_cast<int>(frame.size() - offset), 0);
        if (n <= 0) throw std::runtime_error("Écriture interrompue");
        offset += n;
    }
}

void read_exact(SOCKET s, char* out, int size) {
    while (size > 0) {
        int n = recv(s, out, size, 0);
        if (n <= 0) throw std::runtime_error("Connexion fermée ou erreur de lecture");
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
        if (size > 1024 * 1024) throw std::length_error("Réponse trop grande");
        std::string body(size, '\0');
        read_exact(s, body.data(), static_cast<int>(size));
        auto result = Json::parse(body);
        switch (ntohs(type)) {
        case 5: std::cout << "Événement " << result << '\n'; break;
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
            throw std::runtime_error("Connexion impossible");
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

Un ramassage réussi affiche `taken` et le stock dans `inventory.resources`. La réponse à INVENTORY contient directement `resources`, éventuellement vide. Un KO termine cette démonstration. Dans une boucle de jeu continue, utiliser son motif et une nouvelle observation pour choisir la prochaine action.
