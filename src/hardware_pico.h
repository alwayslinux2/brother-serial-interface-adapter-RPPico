// ==============================================
// hardware_pico.h — Pin Definitions, Helpers, and Setup
// ==============================================
//
// All hardware-specific definitions for RP Pico 2/2W.
//
// Signal lines use a hybrid approach:
//   Idle:        High-Z (prevents backfeeding when typewriter is off)
//   Transmitting: Push-pull (fast, clean edges)
//
#ifndef HARDWARE_PICO_H
#define HARDWARE_PICO_H

#include <stdint.h>
#include <stdbool.h>
#include <hardware/gpio.h>

#ifdef __cplusplus
extern "C" {
#endif

// ==============================================
// Pin Definitions
// ==============================================

// Host UART0 — GP0..GP3
#define PIN_UART_TX     0
#define PIN_UART_RX     1
#define PIN_UART_CTS    2
#define PIN_UART_RTS    3

// Brother typewriter bus — actual board wiring
// Note: these differ from the original HANDOFF_PLAN.md mapping because the
// physical board/layout routes the Brother plug to these GPIOs and keeps
// the power-sense input on a plain digital pin.
#define PIN_SI          16      // Data to typewriter
#define PIN_SO          17      // Data from typewriter
#define PIN_SCK         18      // Bus clock, idle HIGH
#define PIN_KBACK       19      // HIGH = typewriter accepted/processed byte
#define PIN_READY       20      // Pull LOW to start a transfer
#define PIN_KBRQ        21      // Rising edge = typewriter wants to send
#define PIN_POWER       22      // Typewriter +5 V rail via voltage divider

#define PIN_STATUS_LED  15      // Spare GPIO for status LED

// ==============================================
// Setup
// ==============================================

void setupPins(void);

// ==============================================
// Pin State Helpers — Hybrid Push-Pull / High-Z
// ==============================================

// ----- SCK (Clock) -----
static inline bool isSCKHigh(void) { return gpio_get(PIN_SCK); }
static inline bool isSCKLow(void)  { return !gpio_get(PIN_SCK); }

void setSCKOutput(bool high);
static inline void setSCKHigh(void) { setSCKOutput(true); }
static inline void setSCKLow(void)  { setSCKOutput(false); }
static inline void setSCKHighZ(void) {
    gpio_set_dir(PIN_SCK, false);
    gpio_disable_pulls(PIN_SCK);
}

// ----- SI (Signal In — we send to typewriter) -----
static inline bool isSIHigh(void) { return gpio_get(PIN_SI); }
static inline bool isSILow(void)  { return !gpio_get(PIN_SI); }

void setSIOutput(bool high);
static inline void setSIHigh(void) { setSIOutput(true); }
static inline void setSILow(void)  { setSIOutput(false); }
static inline void setSIHighZ(void) {
    gpio_set_dir(PIN_SI, false);
    gpio_disable_pulls(PIN_SI);
}

// ----- SO (Signal Out — we receive from typewriter) -----
static inline bool isSOHigh(void) { return gpio_get(PIN_SO); }
static inline bool isSOLow(void)  { return !gpio_get(PIN_SO); }

// ----- READY (we control) -----
static inline bool isREADYHigh(void) { return gpio_get(PIN_READY); }
static inline bool isREADYLow(void)  { return !gpio_get(PIN_READY); }

void setREADYOutput(bool high);
static inline void setREADYHigh(void) { setREADYOutput(true); }
static inline void setREADYLow(void)  { setREADYOutput(false); }
static inline void setREADYHighZ(void) {
    gpio_set_dir(PIN_READY, false);
    gpio_disable_pulls(PIN_READY);
}

// ----- KBRQ (Keyboard Request — typewriter pulls HIGH) -----
static inline bool isKBRQHigh(void) { return gpio_get(PIN_KBRQ); }
static inline bool isKBRQLow(void)  { return !gpio_get(PIN_KBRQ); }

// ----- KBACK (Keyboard Acknowledge — typewriter resets HIGH when done) -----
static inline bool isKBACKHigh(void) { return gpio_get(PIN_KBACK); }
static inline bool isKBACKLow(void)  { return !gpio_get(PIN_KBACK); }

// ----- POWER (Typewriter power detection) -----
bool isTypewriterPowered(void);

// ----- Idle discipline -----
void setBusPinsHighZ(void);

#ifdef __cplusplus
}
#endif

#endif // HARDWARE_PICO_H
