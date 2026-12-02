// CI-03, CI-04, ERR-02, ERR-07, MEM-06, TYP-06: the vendor UART wrapper, the
// modem on top of it, and protocol decoding.
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "fake_vendor_uart.hpp"
#include <ceg/modem.hpp>
#include <ceg/uart.hpp>
#include <ceg/wire.hpp>

namespace
{
std::vector<std::byte> make_bytes(std::size_t n)
{
    std::vector<std::byte> bytes(n);
    for(std::size_t i = 0; i < n; ++i)
    {
        bytes[i] = static_cast<std::byte>(i);
    }
    return bytes;
}

TEST(vendor_uart, sends_nothing_for_an_empty_span)
{
    vendor_uart_handle handle;
    ceg::vendor_uart uart(handle);
    EXPECT_TRUE(uart.write({}).has_value());
    EXPECT_TRUE(handle.calls.empty());
}

TEST(vendor_uart, splits_writes_longer_than_the_c_api_length_type)
{
    vendor_uart_handle handle;
    ceg::vendor_uart uart(handle);
    const auto data = make_bytes(65535 + 65535 + 2);
    ASSERT_TRUE(uart.write(data).has_value());
    ASSERT_EQ(handle.calls.size(), 3U);
    EXPECT_EQ(handle.calls[0].size, 65535);
    EXPECT_EQ(handle.calls[1].size, 65535);
    EXPECT_EQ(handle.calls[2].size, 2);
    EXPECT_EQ(handle.calls[1].bytes.front(),
              static_cast<std::uint8_t>(65535 % 256));
}

TEST(vendor_uart, maps_each_status_and_stops_at_the_first_error)
{
    struct case_
    {
        int status;
        ceg::uart_error error;
    };
    for(const auto [status, error] :
        {case_{VENDOR_BUSY, ceg::uart_error::busy},
         case_{VENDOR_TIMEOUT, ceg::uart_error::timeout},
         case_{VENDOR_ERROR, ceg::uart_error::hardware},
         case_{42, ceg::uart_error::hardware}})
    {
        vendor_uart_handle handle;
        handle.statuses = {VENDOR_OK, status};
        ceg::vendor_uart uart(handle);
        const auto result = uart.write(make_bytes(65535 * 3));
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), error);
        EXPECT_EQ(handle.calls.size(), 2U); // the third chunk isn't sent
    }
}

TEST(modem, init_sends_exactly_the_four_command_bytes)
{
    vendor_uart_handle handle;
    ceg::vendor_uart uart(handle);
    ceg::modem modem(uart);
    ASSERT_TRUE(modem.init().has_value());
    ASSERT_EQ(handle.calls.size(), 1U);
    EXPECT_EQ(handle.calls[0].bytes,
              (std::vector<std::uint8_t>{'A', 'T', '\r', '\n'}));
}

TEST(modem, init_propagates_uart_errors)
{
    vendor_uart_handle handle;
    handle.statuses = {VENDOR_TIMEOUT};
    ceg::vendor_uart uart(handle);
    ceg::modem modem(uart);
    EXPECT_EQ(modem.init().error(), ceg::uart_error::timeout);
}

constexpr std::array<std::byte, 4> header_bytes(std::uint16_t id,
                                                std::uint16_t length)
{
    return {static_cast<std::byte>(id & 0xFFU),
            static_cast<std::byte>(id >> 8U),
            static_cast<std::byte>(length & 0xFFU),
            static_cast<std::byte>(length >> 8U)};
}

TEST(wire, decodes_little_endian_fields_independent_of_host_order)
{
    constexpr auto bytes = header_bytes(0x1234, 0x0100);
    constexpr auto header = ceg::decode_header(bytes);
    static_assert(header.has_value() && header->id == 0x1234 &&
                  header->length == 0x0100);
    EXPECT_EQ(header->id, 0x1234);
}

TEST(wire, rejects_short_input_and_oversized_length)
{
    const auto bytes = header_bytes(1, 257);
    EXPECT_EQ(ceg::decode_header(std::span(bytes).first(3)).error(),
              ceg::decode_error::too_short);
    EXPECT_EQ(ceg::decode_header(bytes).error(),
              ceg::decode_error::length_too_large);
}

} // namespace
