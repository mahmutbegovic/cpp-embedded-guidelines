#ifndef CEG_MAC_ADDRESS_HPP
#define CEG_MAC_ADDRESS_HPP

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>

namespace ceg
{

// [mac_address]
struct mac_address
{
    static constexpr std::size_t c_octets = 6;
    std::array<std::uint8_t, c_octets> bytes{};

    friend constexpr bool operator==(const mac_address &,
                                     const mac_address &) = default;
};

// Parses "XX:XX:XX:XX:XX:XX" with hexadecimal digits in either case.
[[nodiscard]] constexpr std::optional<mac_address>
parse_mac(std::string_view str) noexcept
{
    constexpr std::size_t c_length = 17;
    if(str.size() != c_length)
    {
        return std::nullopt;
    }

    mac_address mac;
    for(std::size_t i = 0; i < mac.bytes.size(); ++i)
    {
        const std::size_t pos = i * 3;
        if(i > 0 && str[pos - 1] != ':')
        {
            return std::nullopt;
        }
        const char *first = str.data() + pos;
        const char *last = first + 2;
        const auto [ptr, ec] = std::from_chars(first, last, mac.bytes[i], 16);
        if(ec != std::errc{} || ptr != last)
        {
            return std::nullopt; // also rejects partial octets such as "0G"
        }
    }
    return mac;
}

// Not constexpr: reaching it during constant evaluation is a compile error.
[[noreturn]] void invalid_mac_address();

// For addresses known at compile time: an invalid one fails the build.
consteval mac_address mac(std::string_view str)
{
    const auto parsed = parse_mac(str);
    if(!parsed)
    {
        invalid_mac_address();
    }
    return *parsed;
}
// [mac_address]

} // namespace ceg

#endif // CEG_MAC_ADDRESS_HPP
