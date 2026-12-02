#ifndef CEG_MODEM_HPP
#define CEG_MODEM_HPP

#include <concepts>
#include <cstddef>
#include <expected>
#include <span>
#include <string_view>

#include <ceg/uart.hpp>

namespace ceg
{

// [modem]
template <typename T>
concept Uart = requires(T &u, std::span<const std::byte> data) {
    { u.write(data) } -> std::same_as<std::expected<void, uart_error>>;
};

// Works with any type satisfying Uart, including the virtual interface.
template <Uart UartImpl> class modem
{
  public:
    explicit modem(UartImpl &uart) noexcept : uart_(&uart)
    {
    }

    [[nodiscard]] std::expected<void, uart_error> init() noexcept
    {
        // string_view excludes the terminating null: 4 bytes are sent.
        constexpr std::string_view c_at = "AT\r\n";
        return uart_->write(std::as_bytes(std::span(c_at)));
    }

  private:
    UartImpl *uart_; // never null: set from a reference
};
// [modem]

} // namespace ceg

#endif // CEG_MODEM_HPP
