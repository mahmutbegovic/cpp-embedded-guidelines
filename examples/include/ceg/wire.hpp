#ifndef CEG_WIRE_HPP
#define CEG_WIRE_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>

namespace ceg
{

// [wire]
// A header received over a link: 16-bit id, then 16-bit payload length, both
// little-endian. The wire format is defined byte by byte, independent of the
// target's struct layout, padding and endianness.
struct packet_header
{
    std::uint16_t id = 0;
    std::uint16_t length = 0;
};

enum class decode_error
{
    too_short,
    length_too_large
};

inline constexpr std::size_t c_header_size = 4;
inline constexpr unsigned c_bits_per_byte = 8;
inline constexpr std::uint16_t c_max_payload = 256;

[[nodiscard]] constexpr std::uint16_t
load_le16(std::span<const std::byte, 2> bytes) noexcept
{
    return static_cast<std::uint16_t>(std::to_integer<std::uint16_t>(bytes[0]) |
                                      std::to_integer<std::uint16_t>(bytes[1])
                                          << c_bits_per_byte);
}

[[nodiscard]] constexpr std::expected<packet_header, decode_error>
decode_header(std::span<const std::byte> in) noexcept
{
    if(in.size() < c_header_size)
    {
        return std::unexpected(decode_error::too_short);
    }
    const packet_header header{.id = load_le16(in.subspan<0, 2>()),
                               .length = load_le16(in.subspan<2, 2>())};
    if(header.length > c_max_payload)
    {
        return std::unexpected(decode_error::length_too_large);
    }
    return header;
}
// [wire]

} // namespace ceg

#endif // CEG_WIRE_HPP
