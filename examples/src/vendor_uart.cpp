#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>

#include <ceg/uart.hpp>
#include <ceg/vendor/vendor_uart.h>

namespace ceg
{

namespace
{
constexpr std::uint32_t c_timeout_ms = 100;

[[nodiscard]] std::expected<void, uart_error>
translate(vendor_status status) noexcept
{
    switch(status)
    {
    case VENDOR_OK:
        return {};
    case VENDOR_BUSY:
        return std::unexpected(uart_error::busy);
    case VENDOR_TIMEOUT:
        return std::unexpected(uart_error::timeout);
    case VENDOR_ERROR:
        return std::unexpected(uart_error::hardware);
    }
    return std::unexpected(uart_error::hardware); // unknown status code
}
} // namespace

// [vendor_uart_write]
std::expected<void, uart_error>
vendor_uart::write(std::span<const std::byte> data) noexcept
{
    // The C API takes a 16-bit nonzero length: send in chunks, and send
    // nothing for an empty span.
    constexpr std::size_t c_max_chunk =
        std::numeric_limits<std::uint16_t>::max();
    while(!data.empty())
    {
        const auto chunk = data.first(std::min(data.size(), c_max_chunk));
        // VENDOR_UART_Transmit is documented not to modify the buffer; its
        // parameter just isn't const.
        auto *bytes = const_cast<std::uint8_t *>(
            reinterpret_cast<const std::uint8_t *>(chunk.data()));
        const auto status = VENDOR_UART_Transmit(
            handle_, bytes, static_cast<std::uint16_t>(chunk.size()),
            c_timeout_ms);
        if(auto result = translate(status); !result)
        {
            return result;
        }
        data = data.subspan(chunk.size());
    }
    return {};
}
// [vendor_uart_write]

} // namespace ceg
