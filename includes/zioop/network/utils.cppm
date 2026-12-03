export module zioop.network.utils;

import std;

export namespace network {

    template<std::unsigned_integral T>
    [[nodiscard]] constexpr T toNetwork(T value) {
        if constexpr (std::endian::native == std::endian::little) {
            return std::byteswap(value);
        } else {
            return value;
        }
    }

    template<std::unsigned_integral T>
    [[nodiscard]] constexpr T toHost(T value) {
        return toNetwork(value);
    }

}