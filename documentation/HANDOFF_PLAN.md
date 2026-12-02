# Handoff Plan — Brother Serial Interface Adapter for RP Pico 2/2W

> This document is the starting point for a clean Pico SDK port of the Arduino firmware in `brother-serial-interface-adapter`.  
> New project location (sibling folder): `../brother-serial-interface-adapter-RPPico`

---

## 1. Goal

Create a working RP Pico 2/2W firmware that sits between a Brother AX-20 (or compatible) typewriter and a 3.3 V UART host with **RTS/CTS hardware flow control**.

The Pico replaces the original Arduino Uno and the original IF-60 interface box.

### What to port

* The complete byte/protocol/state-machine layer from the Arduino firmware.
* The synchronous Brother bus interface, implemented in a **PIO state machine**.
* UART + RTS/CTS host communication.

### What to leave behind

* `protocol-analysis/` (Python notebooks, logs, `.pkl`/`.vcd` captures).
* Reverse-engineering documentation — keep a link to the original repo.
* USB-as-primary-host interface (replaced by the hardware UART).

---

## 2. Hardware pinning

### Host UART — GP0..GP3 (left side of Pico 2)

| Pico pin | UART0 function | Direction | Wire to host |
|----------|----------------|-----------|--------------|
| GP0 | TX | Pico → host | RX |
| GP1 | RX | Host → Pico | TX |
| GP2 | CTS | Host → Pico | CTS |
| GP3 | RTS | Pico → host | RTS |

*All four signals are 3.3 V only.*  The host must also share GND with the Pico.

### Brother typewriter bus — GP15 + GP16..GP22 (right side of Pico 2)

> **Note:** The mapping below reflects the actual board wiring used by this firmware. The physical layout routes the Brother connector to these GPIOs and keeps the power-sense input on a plain digital pin rather than ADC0.

| Pico pin | Bus signal | Direction | Notes |
|----------|------------|-----------|-------|
| GP16 | SI | Pico → typewriter | Data to typewriter |
| GP17 | SO | Typewriter → Pico | Data from typewriter |
| GP18 | SCK | Pico → typewriter | Bus clock, idle HIGH |
| GP19 | KBACK | Typewriter → Pico | HIGH after an SI transfer = byte accepted/processed; forced LOW by first SCK falling edge |
| GP20 | READY | Pico → typewriter | Pull LOW to start a transfer; wired to KBRQ inside the typewriter |
| GP21 | KBRQ | Typewriter → Pico | Idle LOW; typewriter pulls HIGH to request a send slot (rising edge) |
| GP22 | POWER_SENSE | Typewriter → Pico | Typewriter +5 V rail via voltage divider |
| GP15 | STATUS_LED | — | Spare GPIO for status LED or scope trigger |

### Typewriter connector reference

| Pin | Signal | Idle | Connect? |
|-----|--------|------|----------|
| 1   | GND | 0 V | **Yes — common ground** |
| 2   | +5 V | +5 V | To voltage divider → GP22 only |
| 3   | SI | 5 V | Through level shifter → GP16 |
| 4   | SO | 5 V | Through level shifter → GP17 |
| 5   | SCK | 5 V | Through level shifter → GP18 |
| 6   | GND | 0 V | Tie to frame ground if desired |
| 7   | KBACK | HIGH after SI, LOW after SO | Through level shifter → GP19 |
| 8   | READY | 5 V | Through level shifter → GP20 |
| 9   | KBRQ | LOW | Through level shifter → GP21 |
| 10  | GND | 0 V | Frame ground |
| 11  | +30 V | — | **Leave unconnected** |
| 12  | +30 V | — | **Leave unconnected** |

**Do NOT power the Pico from the typewriter +5 V rail.** The original project suggests the rail exists, but the Pico 2 draws too much current to assume it is safe. Power the Pico separately and share GND.

---

## 3. Electrical interface

The Brother bus is **5 V TTL**. The Pico is **3.3 V and not 5 V tolerant.** All six bus signals and the power-sense input must be conditioned.

### Option A: 74LVC245 breakouts (you already have these)

* 74LVC245 is 5 V-tolerant on inputs when powered at 3.3 V.
* Outputs are 3.3 V.
* It is **unidirectional**, so you need at least two breakouts:
  * One configured `Pico → Typewriter` for SCK, SI, READY.
  * One configured `Typewriter → Pico` for SO, KBRQ, KBACK.
* **Caveat:** the typewriter inputs will only see ~3.3 V HIGH. For TTL that is above VIH (2.0 V), so it will probably work, but noise margin is reduced compared with the original 5 V drive.

### Option B: BSS138 / TXS0108 bidirectional level shifter

* Gives a proper 5 V HIGH on the typewriter side while the Pico side stays at 3.3 V.
* One 4-channel module for SCK/SI/READY/SO and another for KBRQ/KBACK, or use an 8-channel module for all six signals.
* This is the **recommended** approach if you have a suitable module in your parts bin.

### Option C: Optocouplers

* **Standard PC817-style optocouplers are too slow** for the ~78 kHz clock edges.
* Only use optocouplers if they are high-speed types (e.g., 6N137, HCPL-063L) and you specifically want galvanic isolation.

### Option D: Open-drain + 5 V pull-ups

* Configure Pico outputs as open-drain: drive LOW, release to High-Z for HIGH.
* Add external 2.2 kΩ–4.7 kΩ pull-ups to +5 V on SCK, SI, and READY.
* Use resistor dividers for SO/KBRQ/KBACK.
* This is the cheapest option but requires strict open-drain discipline in firmware; accidentally driving a pin HIGH into a 5 V pulled line can damage the Pico.

### Recommendation

1. Look first for a **BSS138 or TXS0108 level-shifter module**.
2. If not available, use **two 74LVC245 breakouts**.
3. If you must use optocouplers, confirm they are high-speed logic types.

### Power sense

* Use a voltage divider from typewriter pin 2 (+5 V) down to ≤3.3 V, e.g., 10 kΩ + 10 kΩ → 2.5 V.
* Feed the divider to GP22.
* Read with `adc_read()` and apply hysteresis, or just use a digital threshold.

---

## 4. PIO implementation

### Why PIO

The Brother bus needs a ~78 kHz clock with deterministic edges and simultaneous full-duplex SI/SO shifting. A PIO state machine removes CPU jitter and lets the CPU handle the READY/KBRQ/KBACK handshake and delays.

### Bus timing facts

* Clock idle state: **HIGH**
* Data set on: falling edge
* Data sampled on: rising edge
* Bit order: MSB first
* This is **SPI mode 3** (despite the original comment calling it mode 1).
* Half-period target: ~6.4 µs → full bit ~12.8 µs → ~78 kHz.

### Proposed PIO program (`brother_bus.pio`)

```pio
.program brother_bus
.side_set 1

.wrap_target
    pull block side 1       ; wait for byte from CPU, SCK stays HIGH
    set x, 7 side 1         ; 8 bits to shift

bitloop:
    out pins, 1 side 0      ; SI bit valid, SCK falling edge
    nop        side 0       ; hold SCK low one cycle for ~50% duty
    in pins, 1 side 1       ; sample SO, SCK rising edge
    jmp x-- bitloop side 1  ; loop, SCK stays high
.wrap
```

### PIO configuration

* `out` base pin: GP16 (SI)
* `in` base pin: GP17 (SO)
* `side-set` base pin: GP18 (SCK)
* `out` shift direction: left (MSB first)
* `in` shift direction: left (MSB first)
* Autopush enabled, threshold 8 bits
* Clock divider chosen so the loop produces ~78 kHz (system clock / divider ≈ 312.5 kHz with the program above)

### CPU/PIO split of labour

| Task | Owner |
|------|-------|
| Drive `READY` LOW/HIGH-Z | CPU (GPIO) |
| Detect `KBRQ` edges | CPU (GPIO IRQ) |
| Poll `KBACK` | CPU |
| 30 µs / 40 µs / 100 µs / 200 µs delays | CPU (`busy_wait_us` or a timer) |
| Shift 8 bits on SCK/SI/SO | PIO |
| Discard SO during SI path; receive SO during SO path | CPU reads PIO RX FIFO |
| Send DEL (0x7F) or 0xFF as SI dummy during SO path | CPU loads dummy byte into PIO TX FIFO |
| Tristate SCK/SI/READY between transfers | CPU reconfigures pins as High-Z inputs |

### PIO idle discipline

When no transfer is active:

* Disable the PIO state machine.
* Reconfigure GP18 (SCK) and GP16 (SI) as inputs with no pull-ups (High-Z).
* Reconfigure GP20 (READY) as input with no pull-up (High-Z).
* This matches the original firmware’s philosophy and prevents back-feeding a powered-off typewriter.

---

## 5. Firmware architecture

### Project layout

```text
brother-serial-interface-adapter-RPPico/
├── CMakeLists.txt
├── pico_sdk_import.cmake
├── pio/
│   └── brother_bus.pio
├── src/
│   ├── main.c
│   ├── hardware_pico.c / hardware_pico.h   # replaces hardware.h
│   ├── transfer_pico.c / transfer_pico.h   # replaces transfer.c/h; uses PIO
│   ├── protocol.c / protocol.h             # reuse from Arduino firmware
│   ├── online.c / online.h                 # reuse
│   ├── escape.c / escape.h                 # reuse
│   ├── translate.c / translate.h           # reuse
│   ├── utf8.c / utf8.h                     # reuse
│   ├── buffers.c / buffers.h               # reuse, add critical sections
│   ├── config.h                            # ported from original
│   └── debug.c / debug.h                   # optional; rewrite for stdio/UART
└── README.md
```

### Modules to reuse almost unchanged

* `protocol.c/h` — state machine contract stays the same.
* `online.c/h` — translation layer stays the same.
* `escape.c/h`, `translate.c/h`, `utf8.c/h` — pure C lookup tables.
* `busseq.h`, `tabstops.h/c` — no hardware dependency.

### Modules to rewrite

* `hardware.h` → `hardware_pico.h` + `.c`
* `transfer.c/h` → `transfer_pico.c/h` (PIO-based)
* `main.cpp` → `main.c` (SDK UART instead of Arduino `Serial`)
* `debug.cpp/h` → optional, rewrite for `printf`/USB debug or a second UART

### Key API changes

| Arduino | Pico SDK |
|---------|----------|
| `micros()` | `time_us_32()` |
| `delay(ms)` | `sleep_ms(ms)` |
| `delayMicroseconds(us)` | `busy_wait_us(us)` |
| `noInterrupts()` / `interrupts()` | `save_and_disable_interrupts()` / `restore_interrupts()` or per-IRQ enable/disable |
| `Serial.read()` / `Serial.write()` | `uart_getc()` / `uart_putc_raw()` |
| `Serial.available()` | `uart_is_readable()` |
| Timer1 ISR | PIO + GPIO IRQ |
| `attachInterrupt()` for KBRQ | `gpio_set_irq_enabled_with_callback()` |

---

## 6. UART host interface

Initialize UART0 on GP0..GP3 with hardware flow control:

```c
uart_init(uart0, 9600);     // or whatever baud
gpio_set_function(0, GPIO_FUNC_UART);  // TX
gpio_set_function(1, GPIO_FUNC_UART);  // RX
gpio_set_function(2, GPIO_FUNC_UART);  // CTS
gpio_set_function(3, GPIO_FUNC_UART);  // RTS
uart_set_hw_flow(uart0, true, true);   // cts, rts
uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
```

* `RTS` tells the host to stop sending when the Pico’s SI buffer is full.
* `CTS` tells the Pico when the host is ready to receive.
* The original software XON/XOFF can be removed or kept as a fallback, but hardware flow control is preferred.

---

## 7. Main loop

Same logical structure as the Arduino firmware:

1. Read as many bytes as possible from UART0 into the SI ring buffer.
2. Run `pollProtocol(&ps)`.
3. If the protocol layer produced bytes for the host, write them to UART0.
4. Repeat.

Keep the call order:

```c
pollTransfer(&ps.ts);   // or the PIO equivalent inside transfer_pico.c
pollProtocol(&ps);      // consumes the one-shot SI/SO done statuses
```

---

## 8. Build system

* CMake project using the Pico SDK.
* Board target: `pico2` or `pico2_w`.
* Link libraries: `pico_stdlib`, `hardware_pio`, `hardware_uart`, `hardware_irq`, `hardware_sync`.
* Generate the PIO header from `brother_bus.pio` with `pico_generate_pio_header()`.
* Enable `stdio_usb` only for debug logging; do **not** route the application UART through USB.

---

## 9. Verification plan

1. **Power-off test** — With the typewriter off, confirm GP16 (SI), GP17 (SO), GP18 (SCK), and GP20 (READY) are High-Z and no current flows back into the Pico.
2. **Power-on detection** — Confirm `isTypewriterPowered()` toggles when the typewriter is switched on/off.
3. **Startup handshake** — Capture the exchange `0xFE` → `0x30` (AX-20 ID) on a logic analyzer.
4. **Clock check** — Verify SCK is ~78 kHz, idle HIGH, and SI/SO phase relative to edges.
5. **SELECT sequence** — Verify `0xF9`, `0xFD`, keyboard ID byte, `0xF4`, pitch bytes.
6. **Print test** — Send ASCII from host; typewriter should print.
7. **Key test** — Press keys on the typewriter; host UART should receive translated characters.
8. **Flow control** — Flood the host interface and confirm RTS/CTS pause/resume correctly.

---

## 10. Known risks and open questions

| Risk | Mitigation |
|------|------------|
| 5 V on a Pico pin destroys the MCU | Always use level shifters/dividers; double-check direction before first power-up. |
| Weak 3.3 V HIGH into Brother inputs | Prefer a bidirectional level shifter; 74LVC245 is acceptable but marginal. |
| PIO clock edge timing | Verify with a scope; adjust PIO clock divider if the typewriter is picky. |
| KBACK can take up to 5 s | Keep `pollTransfer` non-blocking; use the existing timeout logic. |
| Open-drain programming mistakes | If using open-drain, never drive SCK/SI/READY HIGH; review pin config carefully. |
| UART host assumes RS-232 levels | Host must be 3.3 V TTL/CMOS, not ±12 V RS-232. Use a USB-TTL adapter if needed. |

---

## 11. Immediate next steps

- [ ] Pick a level-shifting solution from the parts bin.
- [ ] Create the sibling folder `brother-serial-interface-adapter-RPPico` and add a `CMakeLists.txt` + Pico SDK import.
- [ ] Copy the portable C modules (`protocol`, `online`, `escape`, `translate`, `utf8`, `buffers`, `config.h`) into `src/`.
- [ ] Write `hardware_pico.h/c` with the GPIO helpers and High-Z helpers.
- [ ] Write `brother_bus.pio` and `transfer_pico.c/h` using PIO.
- [ ] Write `main.c` with UART0 + RTS/CTS init and the main loop.
- [ ] Build, flash, and verify with a logic analyzer.

---

*Original reverse-engineering work and protocol documentation remain in `../brother-serial-interface-adapter`.*
