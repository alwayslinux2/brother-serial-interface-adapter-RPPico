// ==============================================
// Brother Serial Interface Firmware — Main Application (Pico)
// ==============================================
//
// Architecture:
//   hardware_pico.h/c   — Pin definitions, helpers, setup
//   buffers.h/c         — Ring buffers for SI (outgoing) and SO (incoming)
//   transfer_pico.h/c   — Single-byte transfer handshake (PIO-based)
//   protocol.h/c        — Multi-byte protocol sequences
//   this file           — Setup, main loop, UART bridge
//
// Data flow:
//   Host serial RX -> siBuffer -> protocol -> transfer -> typewriter
//   Typewriter -> transfer -> protocol -> soBuffer -> Host serial TX
//
// The host serial interface is selected in config.h:
//   USE_USB_CDC_BRIDGE 0  -> UART0 on GP0..GP3
//   USE_USB_CDC_BRIDGE 1  -> USB CDC via stdio_usb
//
#include <pico/stdlib.h>
#include <hardware/gpio.h>
#include <stdio.h>

#include "hardware_pico.h"
#include "buffers.h"
#include "transfer_pico.h"
#include "protocol.h"
#include "config.h"
#include "debug.h"
#include "host_serial.h"

// ==============================================
// Global State
// ==============================================

#if FLOWCONTROL_ENABLED
static bool flowStopped = false;
#endif

static Protocol ps;

// ==============================================
// Flow Control
// ==============================================

#if FLOWCONTROL_ENABLED
static void manageFlowControl(void) {
    uint16_t bufLevel = siBufferCount();

    if (!flowStopped && bufLevel >= FLOW_HIGH_WATER) {
        host_serial_write(0x13); // XOFF
        flowStopped = true;
        DBG_EVENT_HEX("FLOW: XOFF SENT, BUFFER AT", bufLevel);
    }
    else if (flowStopped && bufLevel <= FLOW_LOW_WATER) {
        host_serial_write(0x11); // XON
        flowStopped = false;
        DBG_EVENT_HEX("FLOW: XON SENT, BUFFER AT", bufLevel);
    }
}
#endif

// ==============================================
// Setup
// ==============================================

int main(void) {
    // USB stdio for debug logging (and optionally the serial bridge)
    stdio_init_all();

    // Set up bus pins
    setupPins();

    // Host serial bridge: UART0 or USB CDC, selected in config.h
    host_serial_init();

    // Wait for hardware to settle
    sleep_ms(1000);

    DBG_INIT();
    buffersInit();
    protocolInit(&ps);

    DBG_EVENT("SETUP COMPLETE");
    if (gpio_get(PIN_POWER))
        DBG_EVENT("TW Power ON");
    else 
        DBG_EVENT("TW Power OFF");

    // ==========================================
    // Main Loop
    // ==========================================
    while (true) {
        // Drain host serial into SI buffer
        uint8_t readCount = 0;
        uint8_t serial_byte;
        while (host_serial_read(&serial_byte) && readCount < 64) {
            if (!siBufferPush(serial_byte)) {
                DBG_ERROR("SI BUFFER FULL - BYTE DROPPED");
            } else {
                readCount++;
            }
        }

#if FLOWCONTROL_ENABLED
        manageFlowControl();
#endif

        if (readCount > 0) {
            DBG_EVENT_HEX("SERIAL READ", readCount);
            DBG_EVENT_HEX("SI BUFFER LEVEL", siBufferCount());
        }

        // Run protocol state machine
        pollProtocol(&ps);

        // Forward SO buffer to host serial
        uint8_t so_byte;
        if (soBufferPop(&so_byte)) {
            DBG_CHAR_EVENT_HEX_CHAR("SERIAL SEND", so_byte);
            host_serial_write(so_byte);
        }
    }
}
