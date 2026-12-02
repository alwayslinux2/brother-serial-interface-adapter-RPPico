// ==============================================
// hardware_pico.c — RP Pico GPIO Helpers
// ==============================================
#include "hardware_pico.h"

#include <pico/stdlib.h>

// ==============================================
// Setup
// ==============================================

void setupPins(void) {
    // Power sense input (typewriter +5 V rail via voltage divider)
    gpio_init(PIN_POWER);
    gpio_set_dir(PIN_POWER, false);
    gpio_disable_pulls(PIN_POWER);

    // Outputs to the typewriter (via open-collector buffers) start as inputs.
    // Enable the Pico's internal pull-ups so the buffer inputs sit high when
    // idle, keeping their open-collector outputs off and letting the TW's
    // pull-ups hold the bus lines high. The PIO output drivers override the
    // weak pull-ups during active transfers.
    gpio_init(PIN_SCK);
    gpio_set_dir(PIN_SCK, false);
    gpio_pull_up(PIN_SCK);

    gpio_init(PIN_SI);
    gpio_set_dir(PIN_SI, false);
    gpio_pull_up(PIN_SI);

    gpio_init(PIN_READY);
    gpio_set_dir(PIN_READY, false);
    gpio_pull_up(PIN_READY);

    // Inputs from the typewriter: no internal pull-ups; the TW drives these.
    gpio_init(PIN_SO);
    gpio_set_dir(PIN_SO, false);
    gpio_disable_pulls(PIN_SO);

    gpio_init(PIN_KBRQ);
    gpio_set_dir(PIN_KBRQ, false);
    gpio_disable_pulls(PIN_KBRQ);

    gpio_init(PIN_KBACK);
    gpio_set_dir(PIN_KBACK, false);
    gpio_disable_pulls(PIN_KBACK);

    // Status LED
    gpio_init(PIN_STATUS_LED);
    gpio_set_dir(PIN_STATUS_LED, true);
    gpio_put(PIN_STATUS_LED, 0);
}

// ==============================================
// Output Pin Helpers
// ==============================================

void setSCKOutput(bool high) {
    gpio_put(PIN_SCK, high);
    gpio_set_dir(PIN_SCK, true);
}

void setSIOutput(bool high) {
    gpio_put(PIN_SI, high);
    gpio_set_dir(PIN_SI, true);
}

void setREADYOutput(bool high) {
    gpio_put(PIN_READY, high);
    gpio_set_dir(PIN_READY, true);
}

// ==============================================
// Power Sense
// ==============================================
//
// Typewriter +5 V rail is divided by 10k/10k -> ~2.5 V at the GPIO.
// The pin is read as a digital input; ~2.5 V is well above Vih so it
// reads HIGH when the typewriter is powered.

bool isTypewriterPowered(void) {
    return gpio_get(PIN_POWER);
}

// ==============================================
// Idle Discipline
// ==============================================

void setBusPinsHighZ(void) {
    setSCKHighZ();
    setSIHighZ();
    setREADYHighZ();
}
