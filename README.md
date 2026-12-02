# brother-serial-interface-adapter-RPPico

Port of the Brother Serial Interface Adapter originally from https://github.com/LooksLikeThomas/brother-serial-interface-adapter which was an Arduino Uno project, to the RP Pico platform.


## Overview

In the 1980s, Brother offered the IF-60 as a hardware interface that connected compatible
electronic typewriters to PCs via RS-232 or Centronics, turning them into daisy-wheel
printers or interactive TTY terminals. The IF-60 translated between the PC's standard
interfaces and the proprietary six-signal "Brother Serial Interface System" bus on the
typewriter connector.

This project replaces the IF-60 with a Raspberry Pi Pico 2. The typewriter
appears as a virtual COM port on any modern PC — no drivers, no IF-60 required.

---

## Compatible Typewriters

The adapter is compatible with typewriters that carry a 12-pin "Brother Serial Interface
System" connector. Two series were tested:

| Series | Connector label | Tested | Other known-compatible models |
|---|---|---|---|
| AX (JP-12X, JP-18) | — | AX-20 ✓ | AX-45, COMPACTRONIC 350, EM-31 |
| CX (JP-16X, JP-16XX) | — | CE-650 ✓ | Professional 400/440/90/80, EM-401, EM-411 |

Typewriters carrying an IF-50 connector may be compatible with unidirectional printer mode from RP Pico to typewriter but is **UNTESTED**.

CX-series models are recognised at power-on and will operate in AX-compatibility
mode (plain ASCII printing), but their extended features — bold, shadow print,
half-line spacing (sub/superscript), and vertical positioning — are **not
implemented**. The CX-series is therefore untested and unsupported beyond basic
printing.

Some AX-20 typewriters were sold WITHOUT the 12-pin connector, and with firmware that didn't initialize said port. The 12 pins exist on the motherboard, but Brother left out some of the attending circuitry, simply not populating some components, and the firmware did not actually initialize the serial peripheral lines. Re-populating these components, and patching the firmware is a whole other project, which I will document later. 

---

## Hardware Requirements

- **Raspberry Pi Pico 2W** (RP2350) 
- **Custom 12-pin connector** — the Brother Serial Interface connector is not a standard part. A 3D-printable FreeCAD model was provided in Thomas Henseler's original project at https://github.com/LooksLikeThomas/brother-serial-interface-adapter under [`hardware/connector-3d-models/`](https://github.com/LooksLikeThomas/brother-serial-interface-adapter/tree/main/hardware/connector-3d-models).
- **USB-A to USB-B cable** — standard Arduino programming cable, doubles as the PC
  connection in normal use.
- **LEVEL SHIFTERS** -- Critical-- the typewriter bus operate at 5 V TTL. Thomas Henseler's original Arduino Uno project got away without this because the UNO is also a 5V TTL device. RP Pico 2W is a 3V3 level device (despite claims that it is partially 5V tolerant)
The 6 data lines are operated as open collector with pull up to 5V. There are 3 data lines TO the typewriter, and 3 data lines FROM the typewriter. Although bidirectional level shifter devices might work, they kind of suck.
I recommend to just use a 74LVC07 for the data going to the TW, powered by the Pico's 3V3 line. This is open collector, allowing the pico to pull a data line to ground, or to release it so the pull up brings it to 5V. The 7407 won't drive up to 3V3. 
For the data coming from the TW, I used a 74LVC245, also powered from the Pico 3V3. This part is tollerant of 5V inputs, and buffers a clean 3V3 output, and behaves correctly during partial shutdown.
Remember to strap all inputs to these two chips to either a signal, or 3V3 or GND, don't leave inputs floating. Power them from the Pico, I used SOIC versions of these, and was able to cram them into a very small PCB package.
- **Reset generator** You could feed the +5V line from the typewriter, through the 74LVC245 to generate a 3V3 power detect line. I decided to be fancy and add a APX809S-40SA-7 (3-pin micropower voltage detector / supervisory reset circuit in an SOT-23 package with a 4.00 V nominal reset threshold and an active-low push-pull output), the output of which still goes through the 74LVC245 (because output is 5V). This means the power detect has a predictable voltage threshold (4V) and there is a built in delay/debounce (.5 seconds of power being stable before it tells the pico that the typewriter is active).

---
## Wiring

### Typewriter Connector Pinout

![Connector pin assignment](img/InterfaceConnectorPinAssignment.svg)

| Pin | Signal | Direction |
|-----|--------|-------------|
| 1   | GND (reference) |  |
| 2   | +5 V (typewriter supply) | +5 V from TW |
| 3   | SI (Serial In) | TO typewriter |
| 4   | SO (Serial Out) | FROM typewriter |
| 5   | SCK (Serial Clock) | TO typewriter |
| 6   | GND | 0 V |
| 7   | KBACK (Keyboard Acknowledge) | FROM typewriter |
| 8   | READY | TO typewriter |
| 9   | KBRQ (Keyboard Request) | FROM typewriter |
| 10  | GND | |
| 11  | ??? | |
| 12  | ??? | |

Pins 11–12 are bridged by the IF-60; no voltage was measured on the CE-650.
Other models may use these pins.
AX-20 has pin 12 grounded. Pin 11 might be mototr power on some typewriters, just don't connect these. 
The 6 data lines are operated as open collector with pull up to 5V. There are 3 data lines TO the typewriter, and 3 data lines FROM the typewriter. Although bidirectional level shifter devices might work, they kind of suck.

You can use the 3D printed connector thing linked above, or if you are re-populating the moterboard that didn't have the connector harness, the motherboard has 12 vias at 2mm spacing, which matches a JST PH 2mm connector, which you can then hook up with a JST PH pigtail, and just pull out the wires you aren't using to make them safe. Route the pigtail lines to your level shifters and then shifters to the pico. I managed to cram the pico and the level shifters into the TW shell just off the left edge of the keyboard, then routed a USB C female panel mount to USB micro B extension cable from the pico around to the back panel, and cut a hole to mount the panel mount. 
--

### RP Pico Wiring

Connect the level shifter lines to the Pico as follows:

| Pico pin | Bus signal | Direction | Notes |
|----------|------------|-----------|-------|
| GP16 | SI | Pico → typewriter | Data to typewriter |
| GP17 | SO | Typewriter → Pico | Data from typewriter |
| GP18 | SCK | Pico → typewriter | Bus clock, idle HIGH |
| GP19 | KBACK | Typewriter → Pico | HIGH after an SI transfer = byte accepted/processed; forced LOW by first SCK falling edge |
| GP20 | READY | Pico → typewriter | Pull LOW to start a transfer; wired to KBRQ inside the typewriter |
| GP21 | KBRQ | Typewriter → Pico | Idle LOW; typewriter pulls HIGH to request a send slot (rising edge) |
| GP22 | POWER_SENSE | Typewriter → Pico | Typewriter +5 V rail via voltage divider or APX reset generator through level shifter|
| GP15 | STATUS_LED | — | Spare GPIO for status LED or scope trigger |

The remaining pins on the typewriter are not connected to the Pico.

---

## Building and Flashing
This project is configured to use the VSC RP Pico extension. You should be able to simply open VSC, open this folder, then the plugin will provide a Pico icon on the left hand bar. In there, you will have action for "Compile Project" and "Run Project (USB)". Compile is obvious, the Run project is how you flash the Pico. The Serial Monitor should detect the USB CDC on the Pico, you can set it to 115200 baud, and enable the "Toggle Terminal Mode" which makes the terminal into a classic bi-directional terminal window. 


## Usage

1. Connect the typewriter via the 12-pin connector and the Arduino via USB.
2. Open any serial terminal at the configured baud rate (default 115200, 8N1):
   ```
   screen /dev/ttyUSB0 115200,cs8,ixon,-crtscts
   ```
   `ixon` enables XON/XOFF software flow control (required — the firmware sends
   XOFF when the buffer fills); `-crtscts` disables hardware flow control; `cs8` = 8N1.
3. Switch on the typewriter. The adapter detects power and initialises automatically.
4. If `AUTO_SELECT` is enabled, the typewriter enters online mode after a short delay.
   Otherwise, send DC1 (`0x11`) to assert SELECT manually.
5. Text sent to the serial port is printed on the typewriter. The Return key on the
   typewriter sends a newline back to the terminal.

**Character set:** The firmware expects plain ASCII input. Multibyte UTF-8 sequences
are forwarded to a transliteration engine that is **not yet complete** — unknown
sequences are silently dropped. Characters outside the installed wheel's repertoire
are either approximated via overstrike sequences (if `OVERSTRIKE_MISSING_ASCII`
is enabled) or substituted with the closest available glyph.

**ANSI formatting:** Bold, italic, and other SGR attributes sent by terminal emulators
are coalesced to the typewriter's underline mechanism when `COAL_SGR_TO_UNDERLINE` is
enabled.

**Flow control:** Software XON/XOFF is active by default. The terminal program must have
XON/XOFF enabled (hence the `ixon` flag above) if the SI buffer fills faster than the
typewriter can print.

### Escape Sequences

**Implemented and working:**

- `ESC+E` / `ESC+R` / `ESC+X` — underline on / off / clear formatting
- `ESC+"` / `ESC+#` — auto line-feed on / off
- `ESC+9` / `ESC+0` / `ESC+B` — set left margin / set right margin / clear margins
- `ESC+1` / `ESC+8` / `ESC+2` — set tab stop / clear tab stop / clear all tabs
- `ESC+US+n` — set character pitch (0x1F + 0xB1/0xB2/0xB3); only takes effect at column 1
- `ESC+HT+n` — absolute horizontal tab to column n
- `ESC+S` — full reset to `config.h` defaults
- `ESC+Y` / `ESC+Z` — print daisy-wheel position 0x20 / 0x7F (wheel probe)
- `ESC+CR+P` — printer reset (simplified; emits 0xF4 + pitch + 0x8B)
- `ESC+[ SGR` — ANSI formatting coalesced to underline (when `COAL_SGR_TO_UNDERLINE=true`)

**Not yet implemented (silently swallowed):**

- `ESC+O` / `ESC+W` / `ESC+F` / `ESC+&` — bold / shadow / double-strike (CX-series only)
- `ESC+U` / `ESC+D` / `ESC+LF` — half line-feed up/down, reverse LF (CX-series only)
- `ESC+T` / `ESC+L` / `ESC+C` — top/bottom/clear vertical margins (CX-series only)
- `ESC+/` / `ESC+\` — auto backward print (CX-series only)
- `ESC+VT+n` / `ESC+RS+n` — absolute vertical tab / set VMI (CX-series only)

---

## Known Limitations & Future Work

**Buffer capacity.**
The IF-60 has an 8 kB buffer; the Arduino Uno adapter defaulted to 1024 bytes (further reduced to 512 in debug mode). XON/XOFF flow control (`ixon`) compensates in interactive use, but programs that send data without honouring XOFF (e.g. plain
`cat > /dev/ttyUSB0`) will overflow the buffer. 
Switching platform to Pico eliminated this constraint, by allowing for the full 8K buffer. 

**Architecture / refactoring.**
The SELECT/DESELECT handling is implemented as a separate 13-state machine. In hindsight it could be unified with the `online.c` BusSequenceBuffer path used for regular printing. Similarly, `translate.c` (stateless character tables) and `utf8.c`
(UTF-8 transliteration) solve related problems but are separate modules;
merging them into a single input-normalisation layer would simplify the code.

**UTF-8 transliteration is incomplete.**
The UTF-8 engine covers common German and West-European characters but is not
exhaustive. Unknown multibyte sequences are silently dropped. Contributions of
additional character mappings for other locales and daisy-wheel variants are
welcome — see `firmware/src/utf8.c` and `firmware/include/translate.h`.

Note, some of the US Keyboard mapping stuff was added by Jeremy Williams, and a PR sent to Thomas, so the Arduino project may or may not contain the US Keyboard mappings depending on him accepting the PR. In US mode, the transliterations actually support a different set of characters because the US daisy wheel has a degree symbol so we can actually implement the letters with a circle above them for Nordic languages, like the angstrum symbol. 

**Untested models.**
Only the AX-20 and CE-650 have been tested. Around two dozen compatible models
exist; compatibility with AX-25, AX-30, EM-31, CE-60, Professional 80/90/400/440
is plausible given the shared bus architecture but unconfirmed.

**Protocol specification is observation-based.**
The entire protocol spec was derived from a single IF-60 unit by black-box signal
analysis; there is no official Brother documentation of the bus protocol. Edge
cases (e.g. ESC+CR+P reset, timing tolerances) may differ across IF-60 firmware
versions.

**Contributing.**
If you own a compatible typewriter model not listed above, or if you have a
daisy wheel with a different character layout and want to contribute keyboard
mappings, please open an issue or pull request.

---

## Protocol Reference

The bus uses a synchronous, master-driven protocol with six signals (SCK, SI, SO, READY,
KBRQ, KBACK). The clock runs at approximately 78 kHz; bytes are transferred MSB-first in
a SPI-like fashion. See Thomas' original project for the protocol write up.





## Attribution

This project is a port to the Raspberry Pi Pico (RP2040) of the
[Brother Serial Interface Adapter](https://github.com/LooksLikeThomas/brother-serial-interface-adapter)
by Thomas Henseler, used under the MIT License. It is a restructured
port rather than a fork; substantial portions of the original code
are retained. See LICENSE for details.

### Modules that were reused almost unchanged

* `protocol.c/h` — state machine contract stays the same.
* `online.c/h` — translation layer stays the same.
* `escape.c/h`, `translate.c/h`, `utf8.c/h` — pure C lookup tables.
* `busseq.h`, `tabstops.h/c` — no hardware dependency.

### Modules that were rewriten

* `hardware.h` → `hardware_pico.h` + `.c`
* `transfer.c/h` → `transfer_pico.c/h` (PIO-based)
* `main.cpp` → `main.c` (SDK UART/USB CDC instead of Arduino `Serial`)
* `debug.cpp/h` → rewriten for `printf`/USB debug or a second UART