#include <nlohmann/json.hpp>
#include <cstdlib>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#else
#include <csignal>
#endif

#include "zioop/network/server.hpp"

import std;
import zioop.core.debug;

namespace {
    std::atomic_bool stopRequested{false};
#ifdef _WIN32

    BOOL WINAPI consoleHandler(DWORD signal) {
        if (signal == CTRL_C_EVENT ||
            signal == CTRL_CLOSE_EVENT) {
            std::println("Received Ctrl-C signal");
            stopRequested = true;
            return TRUE;
        }

        return FALSE;
    }

    void registerSignalHandlers() {
        SetConsoleCtrlHandler(consoleHandler, TRUE);
    }

#else

    void signalHandler(int signal) {
        if (signal == SIGINT || signal == SIGTERM) {
            stopRequested = true;
        }
    }

    void registerSignalHandlers() {
        std::signal(SIGINT, signalHandler);
        std::signal(SIGTERM, signalHandler);
    }

#endif
}

int main(const int argc, char *argv[]) {
    registerSignalHandlers();

    try {

        const std::string host  = argc > 1 ? argv[1] : "127.0.0.1";
        const std::uint16_t port= argc > 2 ? static_cast<std::uint16_t>(std::stoi(argv[2])) : 9090;
        const int width         = argc > 3 ? std::stoi(argv[3]) : 10;
        const int height        = argc > 4 ? std::stoi(argv[4]) : 10;
        const std::uint32_t seed = argc > 5
            ? static_cast<std::uint32_t>(std::stoul(argv[5]))
            : std::random_device{}();

        std::println("Started on {}:{} size({}, {}) seed: {}", host, port, width, height, seed);

        auto matrix = game::Matrix(width,height, seed);
        network::Server server(host, port, matrix);

        std::thread serverThread([&server] {
            std::println("Running server");
            server.Start();
        });

        while (!stopRequested) {
            const auto nextTick =
                    std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
            server.tick();

            std::this_thread::sleep_until(nextTick);
        }
        std::println("Stopped server");
        server.stop();
        serverThread.join();

        return EXIT_SUCCESS;
    } catch (const std::invalid_argument &) {
        core::err("Invalid arguments, must be integer");
        return EXIT_FAILURE;
    }
}
