export module zioop.core.debug;

import std;

namespace core {

    export enum class Level { DEBUG, INFO, WARNING, ERROR };

    export inline auto threshold = Level::DEBUG;

    inline std::mutex &outputMutex() {
        static std::mutex mutex;
        return mutex;
    }

    constexpr std::string_view name(const Level level) {
        constexpr std::array names{"DEBUG", "INFO", "WARNING", "ERROR"};
        return names[std::to_underlying(level)];
    }

    template <typename ... Args>
    void write(const Level level, std::format_string<Args...> format, Args && ... args) {
        if (level < threshold) return;
        const auto now =
            std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
        const auto text = std::format(format, std::forward<Args>(args)...);
        std::scoped_lock lock(outputMutex());
        std::println(std::cerr, "[{:%T}] [{}] [{}] {}", now, name(level), std::this_thread::get_id(), text);
    }

    export template <typename... Args>
    void debug(std::format_string<Args...> message, Args &&...a) {
        write(Level::DEBUG, message, std::forward<Args>(a)...);
    }

    export template <typename... Args>
    void info(std::format_string<Args...> message, Args &&...a) {
        write(Level::INFO, message, std::forward<Args>(a)...);
    }

    export template <typename... Args>
    void warn(std::format_string<Args...> message, Args &&...a) {
        write(Level::WARNING, message, std::forward<Args>(a)...);
    }

    export template <typename... Args>
    void err(std::format_string<Args...> message, Args &&...a) {
        write(Level::ERROR, message, std::forward<Args>(a)...);
    }

}