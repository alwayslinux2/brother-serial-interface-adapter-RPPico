// ==============================================
// transfer_pico.h — Single-Byte Transfer Layer
// ==============================================
//
// Handles the low-level handshake for transferring one byte
// between interface (Pico) and typewriter.
//
// The protocol layer controls this module through:
//   transferQueueSI()  — request sending a byte
//   pollTransfer()     — run the state machine, get status back
//
#ifndef TRANSFER_PICO_H
#define TRANSFER_PICO_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ==============================================
// Transfer State Machine
// ==============================================

typedef enum {
    TS_NOT_INIT,
    TS_IDLE,
    TS_SI_SYN,
    TS_SI_TRANSFER,
    TS_SI_BUSY,
    TS_SI_FIN,
    TS_SO_SYN,
    TS_SO_ACK,
    TS_SO_TRANSFER,
    TS_SO_BUSY,
    TS_SO_FIN,
    TS_ERROR
} TransferState;

// ==============================================
// Transfer Status
// ==============================================
//
// CONTRACT: TS_STATUS_SI_DONE, TS_STATUS_SO_DONE, and
// TS_STATUS_TIMEOUT are returned exactly once.
//
typedef enum {
    TS_STATUS_NOT_INIT,
    TS_STATUS_IDLE,
    TS_STATUS_SI_BUSY,
    TS_STATUS_SI_DONE,
    TS_STATUS_SO_BUSY,
    TS_STATUS_SO_DONE,
    TS_STATUS_TIMEOUT,
    TS_STATUS_ERROR
} TransferStatus;

// ==============================================
// Transfer Struct
// ==============================================

typedef struct {
    TransferState state;
    uint32_t stateEnteredAt;    // time_us_32() when state was entered
    bool lastWasSI;
    uint8_t receivedByte;
} Transfer;

// ==============================================
// Public API
// ==============================================

void transferClearFlags(void);
void transferInit(Transfer *ts);
void transferDeinit(Transfer *ts);
TransferStatus pollTransfer(Transfer *ts);
bool transferQueueSI(Transfer *ts, uint8_t byte);

#ifdef __cplusplus
}
#endif

#endif // TRANSFER_PICO_H
