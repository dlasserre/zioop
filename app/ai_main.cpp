#include <nlohmann/json.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#include <cstdlib>

#include "zioop/ai/bot.hpp"
#include "zioop/ai/claude.hpp"
#include "zioop/network/protocol.hpp"

import std;

namespace {
    std::atomic_bool stopRequested{false};

    BOOL WINAPI handleConsoleSignal(DWORD signal) {
        if (signal == CTRL_C_EVENT || signal == CTRL_BREAK_EVENT) {
            stopRequested = true;
            return TRUE;
        }
        return FALSE;
    }
}


int main() {
    SetConsoleCtrlHandler(handleConsoleSignal, TRUE);

    int exitCode = EXIT_FAILURE;

    try {
        const auto bot = std::make_unique<ai::Claude>("127.0.0.1", std::uint16_t{9090});
        bot->run(stopRequested);
        exitCode = EXIT_SUCCESS;
    } catch (const std::exception &error) {
        std::println(std::cerr, "{}", error.what());
        exitCode = EXIT_FAILURE;
    }

    return exitCode;
}
