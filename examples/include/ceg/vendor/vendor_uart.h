/* Stand-in for a vendor's C UART driver API, in the style of common MCU
 * vendor HALs. The examples and tests build against this declaration; tests
 * link a fake implementation. */
#ifndef CEG_VENDOR_UART_H
#define CEG_VENDOR_UART_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    VENDOR_OK = 0,
    VENDOR_ERROR = 1,
    VENDOR_BUSY = 2,
    VENDOR_TIMEOUT = 3
} vendor_status;

typedef struct vendor_uart_handle vendor_uart_handle;

/* Transmits size bytes (size must be nonzero). Documented not to modify the
 * buffer, although the parameter isn't const. */
vendor_status VENDOR_UART_Transmit(vendor_uart_handle *handle, uint8_t *data,
                                   uint16_t size, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif /* CEG_VENDOR_UART_H */
