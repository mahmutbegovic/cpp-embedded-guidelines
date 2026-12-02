#ifndef CEG_UART_HPP
#define CEG_UART_HPP

#include <cstddef>
#include <expected>
#include <span>

// Incomplete type from the vendor C header; naming it needs no include.
struct vendor_uart_handle;

namespace ceg
{

// [uart]
enum class uart_error
{
    busy,
    timeout,
    hardware
};

class uart
{
  public:
    [[nodiscard]] virtual std::expected<void, uart_error>
    write(std::span<const std::byte> data) noexcept = 0;

  protected:
    uart() = default;
    ~uart() = default;
    uart(const uart &) = default;
    uart &operator=(const uart &) = default;
    uart(uart &&) = default;
    uart &operator=(uart &&) = default;
};
// [uart]

// [vendor_uart]
// Wraps the vendor C driver. Only vendor_uart.cpp includes the C header.

class vendor_uart final : public uart
{
  public:
    explicit vendor_uart(::vendor_uart_handle &handle) noexcept
        : handle_(&handle)
    {
    }

    [[nodiscard]] std::expected<void, uart_error>
    write(std::span<const std::byte> data) noexcept override;

  private:
    ::vendor_uart_handle *handle_; // never null: set from a reference
};
// [vendor_uart]

} // namespace ceg

#endif // CEG_UART_HPP
