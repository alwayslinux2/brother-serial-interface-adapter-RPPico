# Hardware Interface — Brother Serial Adapter for RP Pico 2/2W

This document describes the electrical wiring between the **RP Pico 2/2W**, the **host UART**, and the **Brother typewriter** 12-pin connector. All typewriter bus signals are **5 V TTL**; the Pico is **3.3 V and not 5 V tolerant**, so every bus signal must pass through a level shifter.

---

## 1. Host UART — GP0..GP3 (3.3 V TTL)

The host connection uses **UART0** on the left-side pins of the Pico. All four signals are 3.3 V only. The host must share GND with the Pico.

| Pico pin | UART0 function | Direction      | Connect to host |
|----------|----------------|----------------|-----------------|
| GP0      | TX             | Pico → host    | Host RX         |
| GP1      | RX             | Host → Pico    | Host TX         |
| GP2      | CTS            | Host → Pico    | Host CTS        |
| GP3      | RTS            | Pico → host    | Host RTS        |
| GND      | —              | Common         | Host GND        |

### Host UART configuration

The firmware configures the host UART as follows:

| Parameter | Default value |
|-----------|---------------|
| Baud rate | **9600**      |
| Data bits | **8**         |
| Parity    | **None**      |
| Stop bits | **1**         |
| Flow control | **RTS/CTS hardware** (preferred) + XON/XOFF software (fallback) |

In other words: **9600 baud, 8N1, with RTS/CTS enabled**.

The baud rate and format are set in `src/config.h` (`SERIAL_BAUD`, `SERIAL_N`, `SERIAL_PARITY`) and applied in `src/main.c`.

- **RTS** (Pico output, GP3) tells the host to stop sending when the Pico cannot accept more data.
- **CTS** (Pico input, GP2) tells the Pico when the host is ready to receive.
- **XON/XOFF** (`0x11` / `0x13`) is also sent by the firmware as a secondary flow-control mechanism if the SI buffer fills faster than hardware handshaking alone can manage.

**Note:** The host must be a 3.3 V TTL/CMOS UART, **not** ±12 V RS-232. Use a USB-to-TTL adapter if necessary.

---

## 2. Brother Typewriter Bus — GP15 + GP16..GP22

The typewriter connector is a 12-pin "Brother Serial Interface System" connector. Pins 11 and 12 carry +30 V and must remain unconnected.

> **Note:** The GPIO mapping below reflects the actual board wiring used by this firmware. The physical layout routes the Brother connector to these GPIOs and keeps the power-sense input on a plain digital pin rather than ADC0.

### 2.1 Typewriter connector pinout

| Pin | Signal  | Idle voltage | Function                                           | Connect?                     |
|-----|---------|--------------|----------------------------------------------------|------------------------------|
| 1   | GND     | 0 V          | Common ground reference                            | **Yes — tie to Pico GND**    |
| 2   | +5 V    | +5 V         | Typewriter logic rail (sense only)                 | To voltage divider → GP22    |
| 3   | SI      | 5 V          | Serial In — data **to** typewriter                 | **Yes, through level shifter** |
| 4   | SO      | 5 V          | Serial Out — data **from** typewriter              | **Yes, through level shifter** |
| 5   | SCK     | 5 V          | Bus clock, idle HIGH                               | **Yes, through level shifter** |
| 6   | GND     | 0 V          | Common ground                                      | Optional — tie to frame GND  |
| 7   | KBACK   | HIGH after SI, LOW after SO | Keyboard Acknowledge — typewriter → Pico | **Yes, through level shifter** |
| 8   | READY   | 5 V          | Transfer start — Pico **pulls LOW**                | **Yes, through level shifter** |
| 9   | KBRQ    | LOW          | Keyboard Request — typewriter pulls **HIGH** to request a send slot | **Yes, through level shifter** |
| 10  | GND     | 0 V          | Frame ground                                       | Optional                     |
| 11  | +30 V   | —            | Motor supply                                       | **Leave unconnected**        |
| 12  | +30 V   | —            | Motor return                                       | **Leave unconnected**        |

### 2.2 Pico-to-typewriter mapping

> **Note:** The mapping below reflects the actual board wiring used by this firmware. It differs from the original `HANDOFF_PLAN.md` reference because the physical layout routes the Brother connector to these GPIOs and keeps the power-sense input on a plain digital pin.

| Pico pin | Bus signal | Direction relative to Pico | Level shift direction | Typewriter pin |
|----------|------------|----------------------------|-----------------------|----------------|
| GP16     | SI         | Pico → typewriter          | 3.3 V → 5 V           | 3              |
| GP17     | SO         | Typewriter → Pico          | 5 V → 3.3 V           | 4              |
| GP18     | SCK        | Pico → typewriter          | 3.3 V → 5 V           | 5              |
| GP19     | KBACK      | Typewriter → Pico          | 5 V → 3.3 V           | 7              |
| GP20     | READY      | Pico → typewriter          | 3.3 V → 5 V           | 8              |
| GP21     | KBRQ       | Typewriter → Pico          | 5 V → 3.3 V           | 9              |
| GP22     | POWER_SENSE| Typewriter → Pico          | 5 V → ≤3.3 V (resistor divider) | 2 |
| GND      | GND        | Common                     | —                     | 1 (and 6/10)   |
| GP15     | STATUS_LED | —                          | —                     | Status LED / scope trigger (optional) |

**Summary of level-shift directions:**
- **Pico → typewriter (3.3 V → 5 V):** SI, SCK, READY
- **Typewriter → Pico (5 V → 3.3 V):** SO, KBACK, KBRQ
- **Power sense (5 V → ~2.5 V):** +5 V rail via resistor divider to GP22

---

## 3. Level-Shifter Options

### Recommended: BSS138 or TXS0108 bidirectional level shifter
- Gives proper 5 V HIGH on the typewriter side while keeping the Pico side at 3.3 V.
- One 4-channel module for SCK/SI/READY/SO and one 2-channel module for KBRQ/KBACK, **or** a single 8-channel module for all six signals.
- Each channel is wired with the **A-side to the Pico** and the **B-side to the typewriter**.
- For unidirectional modules, orient the channel so the 3.3 V side faces the Pico and the 5 V side faces the typewriter.

### Acceptable alternative: 74LVC245 (unidirectional)
- 74LVC245 is 5 V-tolerant on inputs when powered at 3.3 V, and outputs 3.3 V.
- You need **two** breakouts:
  - One configured **Pico → Typewriter** for SCK, SI, READY.
  - One configured **Typewriter → Pico** for SO, KBRQ, KBACK.
- Caveat: the typewriter inputs will only see ~3.3 V HIGH. For TTL this is above VIH (2.0 V), so it will probably work, but noise margin is reduced compared with a true 5 V drive.

### Not recommended: standard optocouplers
- Standard PC817-style optocouplers are too slow for the ~78 kHz clock edges.
- Only use optocouplers if they are high-speed logic types (e.g., 6N137, HCPL-063L) and you specifically want galvanic isolation.

### Possible with care: open-drain + 5 V pull-ups
- Configure Pico outputs as open-drain: drive LOW, release to High-Z for HIGH.
- Add external 2.2 kΩ–4.7 kΩ pull-ups to +5 V on SCK, SI, and READY.
- Use resistor dividers for SO/KBRQ/KBACK.
- This is the cheapest option but requires strict open-drain discipline in firmware; accidentally driving a pin HIGH into a 5 V pulled line can damage the Pico.

---

## 4. Power Sense Divider

Typewriter pin 2 (+5 V) must be divided down to ≤3.3 V before connecting to GP22.

Suggested divider:

```text
+5 V (pin 2) ---- 10 kΩ ---- GP22 ---- 10 kΩ ---- GND
```

This produces ~2.5 V at GP22 when the typewriter is on. The firmware reads GP22 as a digital input; with a 10 kΩ/10 kΩ divider the pin reads HIGH when the typewriter is powered.

---

## 5. Powering the Pico

**Do NOT power the Pico from the typewriter +5 V rail.** The Pico 2 draws too much current to assume the typewriter regulator can supply it safely.

- Power the Pico separately via USB or a dedicated 5 V supply.
- Tie the Pico GND to typewriter pin 1 (and pins 6/10 if desired) so all signals share a common reference.

---

## 6. Wiring Checklist

- [ ] Confirm every typewriter signal (SI, SO, SCK, READY, KBRQ, KBACK) passes through a level shifter.
- [ ] Confirm SI/SCK/READY are shifted **Pico → typewriter** (3.3 V → 5 V).
- [ ] Confirm SO/KBACK/KBRQ are shifted **typewriter → Pico** (5 V → 3.3 V).
- [ ] Confirm +5 V (pin 2) goes through a voltage divider before GP22.
- [ ] Confirm pins 11 and 12 (+30 V) are **not connected**.
- [ ] Confirm Pico GND is tied to typewriter GND (pin 1).
- [ ] Confirm the host UART is 3.3 V TTL, not RS-232.
- [ ] Power the Pico separately from the typewriter.

---

## 7. Quick Reference Table

| Signal | Pico pin | Typewriter pin | Level-shift direction | Notes |
|--------|----------|----------------|------------------------|-------|
| UART TX | GP0 | — | — | Host RX |
| UART RX | GP1 | — | — | Host TX |
| UART CTS | GP2 | — | — | Host CTS |
| UART RTS | GP3 | — | — | Host RTS |
| SI | GP16 | 3 | 3.3 V → 5 V | Data to typewriter |
| SO | GP17 | 4 | 5 V → 3.3 V | Data from typewriter |
| SCK | GP18 | 5 | 3.3 V → 5 V | Idle HIGH |
| KBACK | GP19 | 7 | 5 V → 3.3 V | HIGH = typewriter accepted byte |
| READY | GP20 | 8 | 3.3 V → 5 V | Pico pulls LOW to start |
| KBRQ | GP21 | 9 | 5 V → 3.3 V | Rising edge = typewriter wants to send |
| STATUS_LED | GP15 | — | — | Optional status LED / trigger |
| POWER_SENSE | GP22 | 2 | 5 V → 2.5 V (divider) | +5 V rail sense |
| GND | GND | 1 | — | Common ground |
