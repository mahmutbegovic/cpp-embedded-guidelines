// Host stand-in for the vendor C driver: records each call and returns the
// scripted status.
#include "fake_vendor_uart.hpp"

extern "C" vendor_status VENDOR_UART_Transmit(vendor_uart_handle *handle,
                                              uint8_t *data, uint16_t size,
                                              uint32_t /*timeout_ms*/)
{
    const std::size_t index = handle->calls.size();
    handle->calls.push_back({{data, data + size}, size});
    if(index < handle->statuses.size())
    {
        return static_cast<vendor_status>(handle->statuses[index]);
    }
    return VENDOR_OK;
}
