// ==============================================
// config.h — Global System Configuration
// ==============================================
//
// Static configuration values included by other parts
// of the program. Adjust these settings to match the
// desired operating mode and hardware setup.
//
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ==============================================
// Debugging
// ==============================================

// Debug Logging Enable
// Controls the inclusion of debug code at compile time.
// Debug 
//
// 0 = Disable debugging (Production build; removes logging overhead)
// 1 = Enable debugging (Writes buffered debug messages to the Serial port)
#define DEBUG_ENABLED 0

// Set to 1 to log per-character SI/SO events (high volume).
// Set to 0 to suppress character-level logging while keeping all other debug output.
#define DEBUG_CHAR_VERBOSE 0

//Debug Buffer config
//
// Size of the debug log ring buffer in bytes                                  
#define DEBUG_BUFFER_SIZE 128
// Max bytes flushed to Serial per flush call (prevents blocking the main loop)
#define DEBUG_FLUSH_CHUNK_SIZE 64

// ==============================================
// Buffers
// ==============================================

// Physical memory allocations
// IF-60 interface provided 8K of buffer. 
#define SI_BUFFER_SIZE (8*1024)

// Buffer size for SO (incoming from typewriter)
#define SO_BUFFER_SIZE (8*1024)

// ==============================================
// Operation Modes
// ==============================================

// System Operation Mode
// internally the typewriter sees this as local echo on (F8) / off (F9).
// in local echo on mode, the TW keyboard bytes jump directly to the printer. In local echo off, keyboard bytes go to outbound serial to PC
// #define MODE_BYTE 0xF8   // Printer Mode  (PC --> Typewriter)
#define MODE_BYTE 0xF9      // Terminal Mode (PC <-> Typewriter)

// Automaticly Start Selecting typewriter when powered on
// If disabled, 0x11 over serial is needed to start communication
#define AUTO_SELECT 1

// Automatic keyboard passthrough when no USB CDC host is connected
// (most useful when USE_USB_CDC_BRIDGE is 1).
// If enabled, keyboard bytes received from the typewriter are echoed
// straight back to the typewriter (without translation/encoding) whenever
// stdio_usb_connected() reports false. Once a USB host connects, keyboard
// bytes are sent to the serial host as usual.
#define AUTO_PASSTHROUGH 1

// ASCII Wheel Selection
// Controls how country/region switches are interpreted based on the wheel used.
//
// true  = ASCII Wheel (Switch UP)
//         The typewriter switch selection for a given country is ignored.
//         Convenient if an ASCII Wheel is used in printer or terminal mode.
//
// false = Non-ASCII Wheel (Switch DOWN)
//         The typewriter switch selection for a given country is taken into account.
//         Convenient if a wheel other than the ASCII wheel is used.
static const bool ASCII_WHEEL = true; // TODO: NOT IMPLEMENTED

// Paper Length Configuration
// Paper length in inches (11 = US Letter, 12 = A4/US Legal)
#define PAPER_LENGTH  11

// Vertical Line Spacing (VMI)
// 1 = single spacing (6 lpi), 2 = double spacing (3 lpi)
#define VMI  1

// Usable lines per page: paper × 6 lpi ÷ VMI, minus 2-line top and bottom margins
#define LINES_PER_PAGE  (PAPER_LENGTH * 6 / VMI - 4)

// ==============================================
// Character Set / Locale Configuration
// ==============================================
//
// Defines the character set of the currently installed daisy wheel.
// This is used by the UTF-8 transliteration engine to decide whether 
// to map a character directly to an ISO-646 hardware equivalent 
// or to approximate it using overstrike sequences.
//
typedef enum {
    LOCALE_INTL_REF,  // International Reference Version (Standard US-ASCII)
    LOCALE_GERMAN,     // German DIN 66003 (Umlauts replace [ \ ] { | } ~)
    LOCALE_US
    // Add future locales here (e.g., LOCALE_FRENCH, LOCALE_UK)
} IsoLocale;

// Active System Locale
// Set this to match the physical daisy wheel currently in the typewriter.
static const IsoLocale SYSTEM_LOCALE = LOCALE_US;

// ==============================================
// Printer Behavior Settings
// ==============================================

// Auto Skip Perforation
// Controls handling of continuous paper perforations.
//
// false = Non-auto skip mode (Ignores continuous paper perforations)
// true  = Auto skip mode (Skips continuous paper perforations)
static const bool AUTO_SKIP_PERFORATION = false; // TODO: NOT IMPLEMENTED

// DC-1/DC-3 Control Codes
// Controls XON/XOFF flow control interpretation.
// false = DC-1/DC-3 control disabled
// true  = DC-1/DC-3 control enabled
static const bool DC_CONTROL = true; // TODO: NOT IMPLEMENTED

// Automatic Line Feed
// Adds an implicit Line Feed (LF) after every Carriage Return (CR).
// Since most computers send both CR+LF for a new line, enabling this
// wont causes two LFs to occur, second LF will be swallowed.
//
// false = Auto line feed off (Standard single spacing)
// true  = Auto line feed on (Double spacing)
static const bool AUTO_LINE_FEED = true;

// Automatic Carriage Return
// Treats standalone LF as CR+LF for Unix/Linux compatibility.
// Also adds +LF to CR coming from Typewriter
// Does not affect explicit CR+LF pairs (handled by CR lookahead).
//
// false = Standalone LF moves paper only (typewriter standard)
// true  = Standalone LF also returns carriage (Unix compatibility)
static const bool AUTO_CARRIAGE_RETURN = true;

// Modern Newline from Typewriter
// Converts bare CR (0x0D) from the typewriter's Return key into LF (0x0A)
// on the serial output. Most modern terminals treat LF (or CR+LF) as the
// line-ending, and a bare CR would just overwrite the current line.
//
// false = Return key sends CR (0x0D) — original IF60 behaviour
// true  = Return key sends LF (0x0A) — modern terminal compatibility
static const bool RETURN_AS_LF = true;

// On a typewriter, backspace doesn't delete the character from the paper. DEL does attempt
// to erase, on typewriters with an erase/lift-off ribbon. So, for a typewriter backspace is really
// just stepping back one character, and it may allow overstrike. 
// This allows the conversion to serial of the Backspace key to be different from the actual delete key
// implemented as a VT terminal CSI cursor left arrow ESC sequence.
static const bool BACKSPACE_AS_LEFT_ARROW = true;

// ANSI Formatting Coalescing (SGR)
//
// Modern terminals send variable-length ANSI CSI SGR sequences to format text
// This setting coalesces all incoming text formatting commands into Underline ON, 
// and all format reset sequences into Underline OFF.
//
// false = Ignore modern ANSI formatting (All CSI-Sequences will be swallowed)
// true  = Map all modern ANSI formatting to the typewriter's underline mechanism
static const bool COAL_SGR_TO_UNDERLINE = true;

// Overstrike Character Substitution
//
// When the installed daisy wheel lacks certain ASCII characters
// (common on national/local wheels), the interface can approximate
// them by overstriking two characters: print the first glyph,
// backspace (0x03), then print the second glyph.
//
// For example, '@' does not exist on a German KB1 wheel.
// With overstrike enabled, serial '@' (0x40) produces:
//   [0x61, 0x03, 0x4F]  — print 'a', backspace, print 'O'
// which visually approximates '@' on paper.
//
// false = Send the wheel's native character at that position
//         This is also the ISO-646 compatible mode
// true  = Overstrike to approximate the missing ASCII glyph
static const bool OVERSTRIKE_MISSING_ASCII = true;

// Pre-fill Horizontal Tab Stops
// Sets a tab stop every N columns on startup (column 1 + N, 1 + 2N, ...).
// 0 = no pre-fill (manual setup only via future ESC+1/ESC+8 sequences).
#define TAB_EVERY_N  8

// Printing Pitch (Characters Per Inch)
// Controls horizontal character density.
// #define PITCH_BYTE 0xB2  // 12cpi
// #define PITCH_BYTE 0xB3  // 15cpi
#define PITCH_BYTE 0xB1     // 10cpi (default)

static inline uint8_t rightMarginForPitch(uint8_t pitch) {
    switch (pitch) {
        case 0xB2: return 84;   // 12 cpi × 7"
        case 0xB3: return 105;  // 15 cpi × 7"
        default:   return 70;   // 10 cpi × 7"
    }
}

// Line Pitch (Line Spacing)
// Controls vertical line spacing density.
// Options: 1.0, 1.5, 2.0, 3.0
static const float LINE_PITCH = 1.0; // TODO: NOT IMPLEMENTED

// ==============================================
// Serial Interface Configuration
// ==============================================

// Host Serial Bridge Interface
//
// Selects the physical interface used for the PC <-> Pico serial bridge.
//
// 0 = Use UART0 on GP0..GP3 (hardware UART with RTS/CTS)
// 1 = Use the USB CDC interface provided by stdio_usb
//
// Note: When USB CDC bridge is selected, the stdio USB interface is used for
// the serial bridge data stream. Therefore, DEBUG_ENABLED must be 0 because
// debug logging also uses the same stdio USB interface and would corrupt
// bridge traffic.
#define USE_USB_CDC_BRIDGE 1

// Serial Data Bits
// false = 7-bit data
// true  = 8-bit data
static const bool SERIAL_N = true;

// Serial Parity
// 0 = No parity (N)
// 1 = Even parity (E)
// 2 = Odd parity (O)
static const uint8_t SERIAL_PARITY = 0;

// Serial Baud Rate
// Speed of the serial connection in bits per second.
// Maximum supported rate: 115200
static const uint32_t SERIAL_BAUD = 115200;

// Software Flow Control (XON/XOFF)
//
// When the SI buffer fills up, the interface sends XOFF to tell
// the PC to stop sending. When the buffer drains, it sends XON
// to resume. The PC's terminal program must have XON/XOFF enabled.
//
// HIGH_WATER: Send XOFF when buffer reaches this level
// LOW_WATER:  Send XON when buffer drops to this level
//

#define FLOWCONTROL_ENABLED 1
#define FLOW_HIGH_WATER (SI_BUFFER_SIZE * 2 / 4)    // Send XOFF above this
#define FLOW_LOW_WATER  (SI_BUFFER_SIZE / 4)        // Send XON below this

// Sanity checks
//#if DEBUG_ENABLED && USE_USB_CDC_BRIDGE
//#error "DEBUG_ENABLED and USE_USB_CDC_BRIDGE cannot both be 1: they share the USB CDC stdio interface"
//#endif

#ifdef __cplusplus
}
#endif

#endif // CONFIG_H