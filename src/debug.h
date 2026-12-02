// ==============================================
// debug.h — Debug Logging Interface
// ==============================================
//
// Buffered debug logging for protocol layer debugging.
// Messages are buffered during execution and flushed
// only when the transfer layer is idle.
//
// Set DEBUG_ENABLED to 0 in config.h to completely
// remove all debugging code from the build.
//
#ifndef DEBUG_H
#define DEBUG_H

#include "config.h"

#if DEBUG_ENABLED

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void debugInit(void);
void debugTransition(int from, int to, int status);
void debugEvent(const char* event);
void debugEventHex(const char* event, uint8_t val);
void debugEventHexChar(const char* event, uint8_t val);
void debugError(const char* error);
void debugFlush(void);
bool debugBufferBusy(void);
bool debugCanFlush(int status);
const char* byte_to_hex_str(unsigned char val);

#ifdef __cplusplus
}
#endif

#define DBG_INIT()                          debugInit()
#define DBG_TRANSITION(from, to, st)        debugTransition((int)(from), (int)(to), (int)(st))
#define DBG_EVENT(evt)                      debugEvent(evt)
#define DBG_EVENT_HEX(evt, val)             debugEventHex(evt, val)
#define DBG_EVENT_HEX_CHAR(evt, val)        debugEventHexChar(evt, val)
#define DBG_ERROR(err)                      debugError(err)
#define DBG_FLUSH_IF_SAFE(status)           do { if (debugCanFlush((int)(status))) debugFlush(); } while(0)
#define DBG_BUFFER_BUSY()                   debugBufferBusy()
#define DBG_B_TO_HEX(val)                   byte_to_hex_str((unsigned)(char)(val))

#if DEBUG_CHAR_VERBOSE
#define DBG_CHAR_EVENT_HEX(evt, val)        DBG_EVENT_HEX(evt, val)
#define DBG_CHAR_EVENT_HEX_CHAR(evt, val)   DBG_EVENT_HEX_CHAR(evt, val)
#else
#define DBG_CHAR_EVENT_HEX(evt, val)        ((void)0)
#define DBG_CHAR_EVENT_HEX_CHAR(evt, val)   ((void)0)
#endif

#else

#define DBG_INIT()                          ((void)0)
#define DBG_TRANSITION(from, to, st)        ((void)0)
#define DBG_EVENT(evt)                      ((void)0)
#define DBG_EVENT_HEX(msg, val)             ((void)0)
#define DBG_EVENT_HEX_CHAR(evt, val)        ((void)0)
#define DBG_ERROR(error)                    ((void)0)
#define DBG_FLUSH_IF_SAFE(status)           ((void)0)
#define DBG_BUFFER_BUSY()                   (false)
#define DBG_B_TO_HEX(val)                   ((void)0)
#define DBG_CHAR_EVENT_HEX(evt, val)        ((void)0)
#define DBG_CHAR_EVENT_HEX_CHAR(evt, val)   ((void)0)

#endif // DEBUG_ENABLED

#endif // DEBUG_H
