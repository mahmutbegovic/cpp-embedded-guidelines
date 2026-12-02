/* Board support stand-in for the fixtures: the vendor UART instance. */
#ifndef CEG_FIXTURE_VENDOR_STUB_H
#define CEG_FIXTURE_VENDOR_STUB_H

#include <ceg/vendor/vendor_uart.h>

#ifdef __cplusplus
extern "C" {
#endif

vendor_uart_handle *board_uart(void);

#ifdef __cplusplus
}
#endif

#endif /* CEG_FIXTURE_VENDOR_STUB_H */
