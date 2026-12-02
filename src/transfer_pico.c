// ==============================================
// transfer_pico.c — Single-Byte Transfer Implementation
// ==============================================
//
// Handles the complete handshake for one byte transfer:
//   SI path: Pull READY, clock 8 bits out via PIO, wait KBACK, release READY
//   SO path: Detect KBRQ, pull READY, clock 8 bits in via PIO, release READY
//
// CPU owns the READY/KBRQ/KBACK handshake and delays.
// PIO state machine owns the SCK/SI/SO bit shifting.
//
// The PIO SM is configured once in transferInit() and then left running.
// It idles stalled on `pull` with SCK/SI high. busXfer() is the only thing
// that touches it: one byte in, one byte out, always paired.
//
#include "transfer_pico.h"
#include "hardware_pico.h"
#include "brother_bus.pio.h"
#include "debug.h"

#include <pico/stdlib.h>
#include <hardware/pio.h>
#include <hardware/irq.h>
#include <hardware/clocks.h>

// ==============================================
// PIO Configuration
// ==============================================

#define BROTHER_BUS_PIO     pio0
#define BROTHER_BUS_SM      0

// Target PIO instruction clock: 4 cycles per bit -> 312.5 kHz -> ~78 kHz SCK
#define BROTHER_BUS_PIO_CLK_HZ  312500.0f

// One byte takes ~103 us. Anything much past that means the SM is wedged.
#define BUS_XFER_TIMEOUT_US 2000

static uint brother_bus_offset;

// ==============================================
// KBRQ Interrupt Flags
// ==============================================

static volatile bool kbrqRising = false;
static volatile bool kbrqFalling = false;

// Tracks whether KBRQ edge detection is currently enabled. Used in TS_IDLE
// to decide whether a high KBRQ level should be treated as a pending SO
// request. Disabled on init so a static-high KBRQ at power-on does not
// trigger an SO transfer before the first SI (startup 0xFE) is sent.
static bool kbrqDetectEnabled = false;

static void clearKBRQFlags(void) {
    kbrqRising = false;
    kbrqFalling = false;
}

void transferClearFlags(void) {
    clearKBRQFlags();
}

// ==============================================
// GPIO IRQ Callback
// ==============================================

static void gpio_callback(uint gpio, uint32_t events) {
    if (gpio != PIN_KBRQ) return;
    if (events & GPIO_IRQ_EDGE_RISE) kbrqRising = true;
    if (events & GPIO_IRQ_EDGE_FALL) kbrqFalling = true;
}

static inline void enableKBRQInterrupt(void) {
    clearKBRQFlags();
    kbrqDetectEnabled = true;
    gpio_set_irq_enabled(PIN_KBRQ, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
}

static inline void disableKBRQInterrupt(void) {
    kbrqDetectEnabled = false;
    gpio_set_irq_enabled(PIN_KBRQ, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, false);
}

// ==============================================
// PIO Setup and the One Transfer Primitive
// ==============================================

static bool pioConfigured = false;

static void setupTransferPIO(void) {
    PIO pio = BROTHER_BUS_PIO;
    uint sm = BROTHER_BUS_SM;

    if (pioConfigured) {
        // Re-init after a typewriter power cycle. Do NOT call pio_add_program()
        // again (it would burn another 9 of the 32 instruction slots per call)
        // and do NOT call pio_sm_init(): it force-executes a JMP whose side-set
        // bit is 0, which drives SCK low while the pin already belongs to PIO.
        // The typewriter counts that as a clock edge. Every forced instruction
        // must carry side-set = 1.
        pio_sm_set_enabled(pio, sm, false);
        pio_sm_clear_fifos(pio, sm);
        pio_sm_restart(pio, sm);
        pio_sm_exec(pio, sm, pio_encode_jmp(brother_bus_offset) | pio_encode_sideset(1, 1));
        pio_sm_set_enabled(pio, sm, true);
        return;
    }

    brother_bus_offset = pio_add_program(pio, &brother_bus_program);
    pio_sm_config c = brother_bus_program_get_default_config(brother_bus_offset);

    sm_config_set_sideset_pins(&c, PIN_SCK);
    sm_config_set_out_pins(&c, PIN_SI, 1);
    sm_config_set_set_pins(&c, PIN_SI, 1);
    sm_config_set_in_pins(&c, PIN_SO);

    // MSB first on the wire: shift left, no autopull/autopush.
    sm_config_set_out_shift(&c, false, false, 32);
    sm_config_set_in_shift(&c, false, false, 8);

    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / BROTHER_BUS_PIO_CLK_HZ);

    pio_sm_init(pio, sm, brother_bus_offset, &c);

    // 1. Set PIO pin directions while the pads are still SIO inputs.
    //    SET PINDIRS carries side-set 0, so SCK must NOT belong to PIO yet.
    const uint32_t out_mask = (1u << PIN_SI) | (1u << PIN_SCK);
    pio_sm_set_pindirs_with_mask(pio, sm, out_mask, out_mask | (1u << PIN_SO));

    // 2. Pre-charge the PIO output latches high. This MUST come after the
    //    direction setup above, because SET PINDIRS would drop SCK low again.
    pio_sm_set_pins_with_mask(pio, sm, out_mask, out_mask);

    // 3. The SET instructions advanced the PC; put it back at the program
    //    start before the SM starts executing.
    pio_sm_restart(pio, sm);

    // 4. Bring SI/SO under PIO control. Leave SCK as an input for now.
    pio_gpio_init(pio, PIN_SI);
    pio_gpio_init(pio, PIN_SO);

    // 5. Run one dummy byte with SCK still disconnected. This lets the SM
    //    settle into its idle loop; any startup transient stays inside PIO.
    pio_sm_put(pio, sm, 0xFF000000u);   // left-aligned for shift-left OSR
    pio_sm_set_enabled(pio, sm, true);

    uint32_t start = time_us_32();
    while (pio_sm_is_rx_fifo_empty(pio, sm)) {
        if (time_us_32() - start > BUS_XFER_TIMEOUT_US) break;
    }
    if (!pio_sm_is_rx_fifo_empty(pio, sm)) {
        (void)pio_sm_get(pio, sm);      // discard the dummy RX word
    }

    // 6. The SM is stalled on `pull block side 1` with SCK latch high, and
    //    PIO direction for SCK was already configured in step 1. Switching
    //    the pad to PIO now makes SCK an output driving high, no glitch.
    pio_gpio_init(pio, PIN_SCK);

    pioConfigured = true;
}

// Clock one byte out and one byte in. Blocks ~103 us.
// Returns the received byte (0..255), or -1 if the SM never answered.
// To send: ignore the return value. To receive: pass 0xFF and use it.
static int busXfer(uint8_t tx) {
    PIO pio = BROTHER_BUS_PIO;
    uint sm = BROTHER_BUS_SM;

    pio_sm_put(pio, sm, (uint32_t)tx << 24);   // left-aligned for shift-left OSR

    uint32_t start = time_us_32();
    while (pio_sm_is_rx_fifo_empty(pio, sm)) {
        if (time_us_32() - start > BUS_XFER_TIMEOUT_US) return -1;
    }
    return (int)(pio_sm_get(pio, sm) & 0xFF);
}

// ==============================================
// State Transition Helper
// ==============================================

static void transitionTo(Transfer *ts, TransferState newState) {
    ts->stateEnteredAt = time_us_32();
    ts->state = newState;
}

static TransferStatus failTransfer(Transfer *ts) {
    disableKBRQInterrupt();
    clearKBRQFlags();
    transitionTo(ts, TS_ERROR);
    return TS_STATUS_ERROR;
}

// ==============================================
// Public: Initialize Transfer Layer
// ==============================================

void transferInit(Transfer *ts) {
    ts->state = TS_IDLE;
    ts->stateEnteredAt = 0;
    ts->lastWasSI = true;
    ts->receivedByte = 0;

    setupTransferPIO();

    // Install callback once, then enable/disable as needed.
    // Leave KBRQ detection disabled until the first SI transfer completes;
    // otherwise a static-high KBRQ during startup would be mistaken for an
    // SO request and we'd send the dummy byte instead of 0xFE.
    gpio_set_irq_enabled_with_callback(PIN_KBRQ,
        GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
        false,
        &gpio_callback);

    clearKBRQFlags();
    kbrqDetectEnabled = false;
}

// ==============================================
// Public: Deinitialize Transfer Layer
// ==============================================

void transferDeinit(Transfer *ts) {
    // Leave the pins under PIO control; just stop the SM. It is parked at
    // `pull` with SCK high, so this does not disturb the bus.
    pio_sm_set_enabled(BROTHER_BUS_PIO, BROTHER_BUS_SM, false);
    disableKBRQInterrupt();
    clearKBRQFlags();
    ts->state = TS_NOT_INIT;
}

// ==============================================
// Public: Request SI Transfer
// ==============================================

static volatile bool siPending = false;
static volatile uint8_t siPendingByte = 0;

bool transferQueueSI(Transfer *ts, uint8_t byte) {
    (void)ts;
    if (siPending) return false;
    siPendingByte = byte;
    siPending = true;
    return true;
}

// ==============================================
// Public: Transfer State Machine
// ==============================================
//
// TS_SI_TRANSFER and TS_SO_TRANSFER are no longer used: the byte shift is a
// single blocking busXfer() call made from TS_SI_SYN / TS_SO_ACK.

TransferStatus pollTransfer(Transfer *ts) {
    uint32_t now = time_us_32();

    switch (ts->state) {

        case TS_NOT_INIT:
            return TS_STATUS_NOT_INIT;

        case TS_IDLE:
            // A request is a high level on KBRQ (edge or level). Edge detection
            // is used when available; the level check is a fallback for pulses
            // that occur while the interrupt is not yet enabled or are missed
            // for any other reason. KBRQ detection is kept disabled until the
            // first SI transfer, so a static-high line at power-up is ignored.
            if (kbrqDetectEnabled && (kbrqRising || isKBRQHigh())) {
                disableKBRQInterrupt();
                clearKBRQFlags();
                transitionTo(ts, TS_SO_SYN);
                return TS_STATUS_SO_BUSY;
            }

            if (siPending) {
                siPending = false;
                disableKBRQInterrupt();
                clearKBRQFlags();
                setREADYLow();
                transitionTo(ts, TS_SI_SYN);
                return TS_STATUS_SI_BUSY;
            }

            return TS_STATUS_IDLE;

        case TS_SI_SYN:
            if (now - ts->stateEnteredAt >= 30) {
                if (busXfer(siPendingByte) < 0) return failTransfer(ts);  // SO ignored
                transitionTo(ts, TS_SI_BUSY);
            }
            return TS_STATUS_SI_BUSY;

        case TS_SI_BUSY:
            if (isKBACKHigh()) {
                transitionTo(ts, TS_SI_FIN);
                return TS_STATUS_SI_BUSY;
            }
            if (now - ts->stateEnteredAt >= 5000000) {
                return failTransfer(ts);
            }
            return TS_STATUS_SI_BUSY;

        case TS_SI_FIN:
            if (now - ts->stateEnteredAt >= 40) {
                ts->lastWasSI = true;
                setREADYHigh();
                // Releasing READY lets KBRQ follow the typewriter's pin 20, so the
                // rising edge here is ours and says nothing about a request. The
                // typewriter drives pin 20 low ~50 us after READY rises, so wait
                // well past that and look at the LEVEL: still high means it is
                // really requesting (released pin 20 while we were busy).
                sleep_us(150);
                enableKBRQInterrupt();          // clears stale flags, enables edge IRQ
                // TS_IDLE will catch a high KBRQ level as a pending SO request.
                transitionTo(ts, TS_IDLE);
                return TS_STATUS_SI_DONE;
            }
            return TS_STATUS_SI_BUSY;

        case TS_SO_SYN:
            if (now - ts->stateEnteredAt >= 100) {
                setREADYLow();
                transitionTo(ts, TS_SO_ACK);
            }
            return TS_STATUS_SO_BUSY;

        case TS_SO_ACK:
            if (now - ts->stateEnteredAt >= 200) {
                // Always send 0xFF as the SI dummy during an SO transfer.
                int rx = busXfer(0xFF);
                if (rx < 0) return failTransfer(ts);
                ts->receivedByte = (uint8_t)rx;
                DBG_EVENT_HEX("SO XFER DONE", ts->receivedByte);
                transitionTo(ts, TS_SO_BUSY);
            }
            return TS_STATUS_SO_BUSY;

        case TS_SO_BUSY:
            if (now - ts->stateEnteredAt >= 100) {
                clearKBRQFlags();
                enableKBRQInterrupt();
                setREADYHigh();
                transitionTo(ts, TS_SO_FIN);
            }
            return TS_STATUS_SO_BUSY;

        case TS_SO_FIN:
            if (kbrqFalling && isKBRQLow()) {
                DBG_EVENT("SO KBRQ FALL");
                clearKBRQFlags();
                ts->lastWasSI = false;
                transitionTo(ts, TS_IDLE);
                return TS_STATUS_SO_DONE;
            }
            // Fallback: if the typewriter released KBRQ while READY was still
            // low, the falling edge was lost. A steady low level after READY
            // has risen means the request is complete.
            if (isKBRQLow()) {
                clearKBRQFlags();
                ts->lastWasSI = false;
                transitionTo(ts, TS_IDLE);
                return TS_STATUS_SO_DONE;
            }
            if (now - ts->stateEnteredAt >= 100000) {
                return failTransfer(ts);
            }
            return TS_STATUS_SO_BUSY;

        case TS_ERROR:
            return TS_STATUS_ERROR;

        default:
            clearKBRQFlags();
            enableKBRQInterrupt();
            transitionTo(ts, TS_IDLE);
            return TS_STATUS_IDLE;
    }
}
