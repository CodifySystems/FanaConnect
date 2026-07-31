# FanaConnect — Device Discovery Results

Completed findings from `USB_Device_Enumeration_Sketch` (64-byte HID reports,
115200 baud). Companion to the blank `Device_Discovery_Worksheet.txt`; this file
holds the actual captured data since the worksheet's 8-byte fields don't fit these
64-byte reports.

- **Tester:** Annalise
- **Capture date:** 2026-07-24
- **Hardware:** Arduino Nano (ATmega328P, old-bootloader clone on COM7) + MAX3421E
  USB Host module (power-wiring repaired & verified 2026-07-24)

---

## Device 1 — USB Handbrake

### Identification
| Field | Value |
|-------|-------|
| Model | Conspit H3 Hydraulic Handbrake |
| VID | `0x3514` (13588) |
| PID | `0x000A` (10) |
| Report length | 64 bytes |
| Report ID | byte `[0]` = `0x01` (constant) |
| Enumeration | reached USB task state `0x90` RUNNING, streams reports |

### Brake pressure axis — CONFIRMED
- **Bytes `[1]` (low) + `[2]` (high nibble) = 12-bit little-endian axis.**
- **Decode:** `brake = report[1] | (report[2] << 8)` → range **0–4095** (`0x000`–`0xFFF`)
- **Released (rest):** `0` — `[1]=0x00 [2]=0x00`
- **Fully engaged (max):** `4095` — `[1]=0xFF [2]=0x0F`
- Verified smooth and monotonic across two full release→engage→release ramps.

Sample points from the ramp (`[1] [2]` → decoded):
| `[1]` | `[2]` | brake value |
|-------|-------|-------------|
| `0x00` | `0x00` | 0 (released) |
| `0x6C` | `0x02` | 620 |
| `0x48` | `0x08` | 2120 |
| `0xFF` | `0x0F` | 4095 (full) |

### Byte `[3]` — secondary, co-varies (NOT YET PINNED DOWN)
Byte `[3]` moves together with the axis (0 → ~`0x24`) but is **not** a clean scaled
copy of `[1:2]`. Likely a second mechanically-linked axis or extended bits. Not
needed for the handbrake mapping; revisit with an isolated slow pull if required.

### Constant / at-rest bytes (ignore for brake)
`[0]=0x01`, `[4]=0x00`, `[5]=0x00`, `[16]=0x40`, `[17]=0x50`, `[48]=0x01`,
`[52]=0x0F`, `[60]=0x01`; all other bytes `0x00`. The non-zero constants
(`[16],[17]`, etc.) are other controls sitting at their rest positions.

### Buttons
None observed on the handbrake during capture — no byte other than `[1]/[2]/[3]`
changed (the sketch flags a change on *any* byte).

### Firmware mapping (verified ~1.4V–4.15V Fanatec AOUT, delivered)
```cpp
// brake: 12-bit LE axis in report bytes [1:2], range 0..4095
uint16_t brake = report[1] | (uint16_t(report[2]) << 8);
// Fanatec analog out verified ~1.4V rest .. 4.15V full DELIVERED (see
// docs/analysis/FanaConnect_Verified_Findings.md); duty targets the
// filter's UNLOADED output, pre-compensated for the measured ~54kOhm
// Fanatec input impedance against the 10kOhm filter resistor (Section
// 4.2.1) -- 85..251 unloaded delivers ~1.4V..4.15V once connected:
//   fanatecValue = HB_DUTY_MIN + (brake - 0) / (4095 - 0) * (HB_DUTY_MAX - HB_DUTY_MIN)
uint8_t fanatecValue = 85 + (uint32_t(brake) * (251 - 85)) / 4095;  // ~85..251
```
This matches `HB_DUTY_MIN`/`HB_DUTY_MAX` in `src/firmware/FanaConnect_Firmware`.
The earlier "0.4V rest / 5.0V full" mapping here was an unsourced placeholder,
and an intermediate "71..212" version didn't yet account for input loading.

---

## Device 2 — USB Sequential Shifter

### Identification
| Field | Value |
|-------|-------|
| Model | Sim-Lab Push-Pull Shifter |
| VID | `0x04D8` (1240) — Microchip-based |
| PID | `0xE75F` (59231) |
| Report length | 1 byte |
| Report ID | none — byte `[0]` is the button bitfield directly |
| Enumeration | reached USB task state `0x90` RUNNING, streams reports |

> Note: this same VID/PID also enumerated as a CDC serial port (COM3) when
> plugged into the PC directly, so it's a composite device; through the MAX3421E
> its HID interface is what we read here.

### Button bitfield — CONFIRMED
Byte `[0]` toggles between these values (rest = `0x00`):

| Action | Byte `[0]` | Bit |
|--------|-----------|-----|
| Rest (nothing pressed) | `0x00` | — |
| **Shift UP** | `0x01` | bit 0 |
| **Shift DOWN** | `0x02` | bit 1 |

Verified with 3 distinct presses each: UP → `0x01` every time, DOWN → `0x02`
every time.

### Simultaneous press — N/A
A rapid up-then-down attempt reported as two separate single-bit events
(`0x01` then `0x02`), never `0x03`. Expected: a sequential shifter is a single
lever, so up + down cannot be actuated at the same time. No debounce needed for a
"both" case.

### Firmware bit checks
```cpp
// shifter: 1-byte report, byte [0] is the button bitfield
if (report[0] & 0x01) { shiftUp();   }  // bit 0
if (report[0] & 0x02) { shiftDown(); }  // bit 1
```

---

## Summary for firmware (device identification + parsing)

| Device | VID | PID | Report len | Parse |
|--------|-----|-----|-----------|-------|
| Handbrake | `0x3514` | `0x000A` | 64 | `brake = report[1] | (report[2] << 8)` → 0..4095 |
| Shifter | `0x04D8` | `0xE75F` | 1 | `up = report[0] & 0x01`, `down = report[0] & 0x02` |
