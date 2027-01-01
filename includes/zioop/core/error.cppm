export module zioop.core.errors;

import std;

namespace core {
    export enum class ErrorCode : std::uint16_t {
        SUCCESS = 0,
        FAILED = 1,
        INVALID_PAYLOAD,
        CLIENT_ID_ALREADY_REGISTERED,
        CELL_NOT_FOUND,
        FAILED_TO_MOVE,
        RITUAL_ALREADY_IN_PROGRESS,
        RITUAL_IN_PROGRESS,
        NOT_ENOUGH_RESOURCES,
        NOT_YET_READY,
        NO_REQUIRED_RESOURCES,
        FAILED_TO_CREATE_MONSTER,
        NO_WATER_ITEM,
        TARGET_NOT_FOUND,
        TARGET_TOO_FAR,
        CANT_TAKE_RESOURCE,
        CANT_GIVE_YOURSELF,
        AGENT_NOT_FOUND,
        GENERIC,
        MESSAGE_TOO_LONG,
        CANT_INIT_CLIENT,
        CELL_FULL,
        RESOURCE_NOT_FOUND,
        INVALID_QUANTITY,
        INVALID_RESOURCE,
        CELL_OUT_OF_MATRIX,
        ALREADY_CURRENT_CELL,
        COUNT
    };

    constexpr auto ERRORS = std::to_array<std::string_view>({
        "Success",
        "Failed",
        "Invalid payload",
        "ClientId already registered.",
        "Cell not found",
        "Failed to move agent.",
        "Ritual already in progress.",
        "Ritual in progress.",
        "Not enough resources.",
        "Agent not yet ready.",
        "You dont have required resources.",
        "Failed to create new monster.",
        "You don't have magic_water item.",
        "Target {} not found.",
        "Target {} is too far.",
        "Cant take resource.",
        "Cant give yourself.",
        "Agent [{}] not found.",
        "{}.",
        "Message too long.",
        "Cant initialize client.",
        "Cell full",
        "Resource not found",
        "Invalid quantity '{}'",
        "Resource {} invalid",
        "Cell out of matrix",
        "Cell target same from current cell",
    });

    static_assert(
        ERRORS.size() == std::to_underlying(ErrorCode::COUNT),
        "Missing error entries"
    );

    constexpr std::string_view getErrorTemplate(const ErrorCode code) noexcept {
        const auto index = std::to_underlying(code);
        return index < ERRORS.size()
            ? ERRORS[index]
            : "Unknown error.";
    }

    export struct Error {
        template <typename ...Args>
        explicit Error(const ErrorCode c, Args&& ...args) : m_code(c) {
            const std::string_view fmt = getErrorTemplate(m_code);
            if constexpr (sizeof...(args) == 0) {
                store(fmt);
            } else {
                try {
                    store(std::vformat(fmt, std::make_format_args(args...)));
                } catch (const std::format_error &e) {
                    const auto reason = e.what();
                    store(std::format("Failed to format string: {}", reason));
                }

            }
        }

        [[nodiscard]] std::string_view message() const noexcept {
            return {m_buffer.data(), m_length};
        }

        [[nodiscard]] constexpr ErrorCode code() const noexcept {
            return m_code;
        }

    private:
        ErrorCode m_code;
        std::array<char, 256> m_buffer{};
        std::size_t m_length = 0;

        void store(std::string_view text) noexcept;
    };
}












