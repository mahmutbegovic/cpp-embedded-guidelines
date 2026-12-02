#ifndef CEG_TESTS_FAKE_VENDOR_UART_HPP
#define CEG_TESTS_FAKE_VENDOR_UART_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include <ceg/vendor/vendor_uart.h>

// The fake's state, behind the C API that vendor_uart.cpp calls.
struct vendor_uart_handle
{
    struct call
    {
        std::vector<std::uint8_t> bytes;
        std::uint16_t size = 0;
    };
    std::vector<call> calls;
    // Status to return for each call in turn; VENDOR_OK once exhausted.
    std::vector<int> statuses;
};

#endif // CEG_TESTS_FAKE_VENDOR_UART_HPP
