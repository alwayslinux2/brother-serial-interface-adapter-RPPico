// ==============================================
// host_serial.h — Host Serial Bridge Abstraction
// ==============================================
//
// Selects between UART0 and USB CDC for the PC-side serial bridge.
// Controlled by USE_USB_CDC_BRIDGE in config.h.
//
// When USE_USB_CDC_BRIDGE is 0:
//   - Uses hardware UART0 on GP0..GP3 with RTS/CTS.
//
// When USE_USB_CDC_BRIDGE is 1:
//   - Uses the stdio_usb CDC interface.
//   - DEBUG_ENABLED must be 0 because both bridge and debug share stdio_usb.
//
#ifndef HOST_SERIAL_H
#define HOST_SERIAL_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#include "hardware_pico.h"

#if USE_USB_CDC_BRIDGE
#include <stdio.h>
#include <pico/stdlib.h>
#else
#include <hardware/uart.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#if USE_USB_CDC_BRIDGE

static inline void host_serial_init(void) {
    // USB CDC is initialized by stdio_init_all() in main.c.
    // No additional UART setup is required.
}

static inline bool host_serial_read(uint8_t *out) {
    int ch = getchar_timeout_us(0);
    if (ch == PICO_ERROR_TIMEOUT) {
        return false;
    }
    *out = (uint8_t)ch;
    return true;
}

static inline void host_serial_write(uint8_t c) {
    putchar((int)c);
}

#else // UART0 bridge

static inline void host_serial_init(void) {
    uart_init(uart0, SERIAL_BAUD);
    gpio_set_function(PIN_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_UART_RX, GPIO_FUNC_UART);
    gpio_set_function(PIN_UART_CTS, GPIO_FUNC_UART);
    gpio_set_function(PIN_UART_RTS, GPIO_FUNC_UART);
    uart_set_hw_flow(uart0, true, true); // CTS, RTS
    uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
}

static inline bool host_serial_read(uint8_t *out) {
    if (!uart_is_readable(uart0)) {
        return false;
    }
    *out = (uint8_t)uart_getc(uart0);
    return true;
}

static inline void host_serial_write(uint8_t c) {
    uart_putc_raw(uart0, c);
}

#endif

#ifdef __cplusplus
}
#endif

#endif // HOST_SERIAL_H
