/* Stand-in vendor driver, compiled with the vendor (base) warning profile. */
#include "vendor_stub.h"

struct vendor_uart_handle
{
    volatile uint32_t *data_register;
};

static vendor_uart_handle g_uart = {(volatile uint32_t *)0x40004404u};

vendor_uart_handle *board_uart(void)
{
    return &g_uart;
}

vendor_status VENDOR_UART_Transmit(vendor_uart_handle *handle, uint8_t *data,
                                   uint16_t size, uint32_t timeout_ms)
{
    (void)timeout_ms;
    for(uint16_t i = 0; i < size; ++i)
    {
        *handle->data_register = data[i];
    }
    return VENDOR_OK;
}
