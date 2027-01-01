export module zioop.core.debug;

import std;

namespace core {

    export enum class Level { Debug, Info, Warning, Error };

    export inline auto threshold = Level::Debug;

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
        write(Level::Debug, message, std::forward<Args>(a)...);
    }

    export template <typename... Args>
    void info(std::format_string<Args...> message, Args &&...a) {
        write(Level::Info, message, std::forward<Args>(a)...);
    }

    export template <typename... Args>
    void warn(std::format_string<Args...> message, Args &&...a) {
        write(Level::Warning, message, std::forward<Args>(a)...);
    }

    export template <typename... Args>
    void err(std::format_string<Args...> message, Args &&...a) {
        write(Level::Error, message, std::forward<Args>(a)...);
    }

}