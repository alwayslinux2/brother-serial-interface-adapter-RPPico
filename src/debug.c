// ==============================================
// debug.c — Debug Logging Implementation
// ==============================================
#include "debug.h"

#if DEBUG_ENABLED

#include <stdio.h>
#include <string.h>
#include <pico/stdlib.h>
#include "transfer_pico.h"
#include "protocol.h"
#include "buffers.h"

static char debugBuffer[DEBUG_BUFFER_SIZE];
static volatile uint16_t bufferHead = 0;
static volatile uint16_t bufferTail = 0;
static volatile bool overflowOccurred = false;
static volatile uint32_t lastLogTime = 0;

static const char OVERFLOW_MSG[] = "[OVERFLOW]\r\n";

static const char* getProtocolStateName(ProtocolState state) {
    switch (state) {
        case PS_OFFLINE:          return "PS_OFFLINE";
        case PS_STARTUP_SETTLE:   return "PS_STARTUP_SETTLE";
        case PS_STARTUP_INIT:     return "PS_STARTUP_INIT";
        case PS_STARTUP_RESPONSE: return "PS_STARTUP_RESPONSE";
        case PS_STANDBY:          return "PS_STANDBY";
        case PS_SELECT:           return "PS_SELECT";
        case PS_ONLINE:           return "PS_ONLINE";
        case PS_DESELECT:         return "PS_DESELECT";
        default:                  return "PS_UNKNOWN";
    }
}

static const char* getTransferStatusName(TransferStatus status) {
    switch (status) {
        case TS_STATUS_NOT_INIT:  return "TS_NOT_INIT";
        case TS_STATUS_IDLE:      return "TS_IDLE";
        case TS_STATUS_SI_BUSY:   return "TS_SI_BUSY";
        case TS_STATUS_SI_DONE:   return "TS_SI_DONE";
        case TS_STATUS_SO_BUSY:   return "TS_SO_BUSY";
        case TS_STATUS_SO_DONE:   return "TS_SO_DONE";
        case TS_STATUS_TIMEOUT:   return "TS_TIMEOUT";
        case TS_STATUS_ERROR:     return "TS_ERROR";
        default:                  return "TS_UNKNOWN";
    }
}

static void bufferCompact(void) {
    if (bufferTail == 0) return;
    uint16_t pending = bufferHead - bufferTail;
    if (pending > 0) {
        memmove(debugBuffer, &debugBuffer[bufferTail], pending);
    }
    bufferHead = pending;
    bufferTail = 0;
}

static void bufferAppend(const char* str) {
    uint16_t len = (uint16_t)strlen(str);

    while (len + sizeof(OVERFLOW_MSG) >= (DEBUG_BUFFER_SIZE - bufferHead)) {
        bufferCompact();
        if (len + sizeof(OVERFLOW_MSG) < (DEBUG_BUFFER_SIZE - bufferHead)) break;
        debugFlush();
        sleep_us(100);
    }

    memcpy(&debugBuffer[bufferHead], str, len);
    bufferHead += len;
}

static void bufferAppendNumber(uint32_t num) {
    char numStr[12];
    snprintf(numStr, sizeof(numStr), "%lu", num);
    bufferAppend(numStr);
}

static void bufferAppendTimestamp(void) {
    uint32_t now = time_us_32();
    uint32_t delta = now - lastLogTime;
    lastLogTime = now;

    bufferAppend("+");
    bufferAppendNumber(delta);
    bufferAppend("us");

    if (delta < 10000) {
        bufferAppend("\t\t");
    } else {
        bufferAppend("\t");
    }
}

void debugInit(void) {
    bufferHead = 0;
    bufferTail = 0;
    overflowOccurred = false;
    lastLogTime = time_us_32();

    sleep_ms(10);
    printf("=== DEBUG START ===\r\n");
    printf("DIFF\t\t[TYPE] DETAILS\t\t\t\t(STATUS)\r\n");
    printf("-----------------------------------------------------------------\r\n");
}

void debugTransition(int from, int to, int status) {
    bufferAppendTimestamp();
    bufferAppend("[TRANS] ");

    const char* nameFrom = getProtocolStateName((ProtocolState)from);
    const char* nameTo   = getProtocolStateName((ProtocolState)to);

    bufferAppend(nameFrom);
    bufferAppend(" -> ");
    bufferAppend(nameTo);

    uint16_t currentLen = (uint16_t)(strlen(nameFrom) + 4 + strlen(nameTo));

    if (currentLen < 16) {
        bufferAppend("\t\t\t\t");
    } else if (currentLen < 24) {
        bufferAppend("\t\t\t");
    } else if (currentLen < 32) {
        bufferAppend("\t\t");
    } else {
        bufferAppend("\t");
    }

    bufferAppend("(");
    bufferAppend(getTransferStatusName((TransferStatus)status));
    bufferAppend(")\r\n");
}

void debugEvent(const char* event) {
    bufferAppendTimestamp();
    bufferAppend("[EVENT] ");
    bufferAppend(event);
    bufferAppend("\r\n");
}

void debugEventHex(const char* event, uint8_t val) {
    bufferAppendTimestamp();
    bufferAppend("[EVENT] ");
    bufferAppend(event);

    uint16_t len = (uint16_t)strlen(event);

    if (len < 8) {
        bufferAppend("\t\t\t");
    } else if (len < 16) {
        bufferAppend("\t\t");
    } else if (len < 24) {
        bufferAppend("\t");
    } else {
        bufferAppend(" ");
    }

    bufferAppend(byte_to_hex_str(val));
    bufferAppend("\r\n");
}

void debugEventHexChar(const char* event, uint8_t val) {
    bufferAppendTimestamp();
    bufferAppend("[EVENT] ");
    bufferAppend(event);

    uint16_t len = (uint16_t)strlen(event);

    if (len < 8) {
        bufferAppend("\t\t\t");
    } else if (len < 16) {
        bufferAppend("\t\t");
    } else if (len < 24) {
        bufferAppend("\t");
    } else {
        bufferAppend(" ");
    }

    bufferAppend(byte_to_hex_str(val));

    char charStr[5] = {' ', '\'', (char)val, '\'', '\0'};
    bufferAppend(charStr);

    bufferAppend("\r\n");
}

void debugError(const char* error) {
    bufferAppendTimestamp();
    bufferAppend("[ERROR] !!");
    bufferAppend(error);
    bufferAppend("\r\n");
}

bool debugCanFlush(int status) {
    return (status != TS_STATUS_SI_BUSY && status != TS_STATUS_SO_BUSY);
}

void debugFlush(void) {
    if (bufferHead == bufferTail && !overflowOccurred) {
        return;
    }

    if (debugBufferBusy()) {
        // If buffer is getting full, force a partial output
    }

    if (overflowOccurred && bufferHead == bufferTail) {
        printf("%s", OVERFLOW_MSG);
        overflowOccurred = false;
        return;
    }

    int pending = bufferHead - bufferTail;
    int chunk = pending;
    if (chunk > DEBUG_FLUSH_CHUNK_SIZE) {
        chunk = DEBUG_FLUSH_CHUNK_SIZE;
    }

    // Use fwrite style: print the chunk
    for (int i = 0; i < chunk; i++) {
        putchar(debugBuffer[bufferTail + i]);
    }

    bufferTail += chunk;

    if (bufferTail == bufferHead) {
        bufferHead = 0;
        bufferTail = 0;
    }
}

bool debugBufferBusy(void) {
    return (bufferHead - bufferTail) > (DEBUG_BUFFER_SIZE * 3 / 4);
}

const char* byte_to_hex_str(unsigned char val) {
    static char buf[5];
    static const char hex_chars[] = "0123456789ABCDEF";

    buf[0] = '0';
    buf[1] = 'x';
    buf[2] = hex_chars[(val >> 4) & 0x0F];
    buf[3] = hex_chars[val & 0x0F];
    buf[4] = '\0';

    return buf;
}

#endif // DEBUG_ENABLED
