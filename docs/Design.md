# FanaConnect — Design

The single design reference for the adapter: what it does, the pinouts, the
circuit, and the bill of materials. It replaces the earlier Scope, Technical
Implementation and Pinout Quick Reference documents (see git history for
those).

Two hardware revisions share this design and one firmware:

| Rev | What it is | Where |
|---|---|---|
| **A** | Hand-built prototype: Arduino Nano + MAX3421E "UHS mini" module | this document, `Build_Guide.md` |
| **B** | Integrated custom PCB (onboard hub, H-pattern and pedal hardware) | `pcb/FanaConnect_PCB_Spec.md` |

**Where numbers come from.** Every electrical figure about Fanatec hardware in
this repo is tagged with one of these, and nothing else should be trusted:

- **Measured** — taken on genuine hardware; written up in
  `analysis/FanaConnect_Verified_Findings.md` (the source of truth).
- **Derived** — calculated from measured values or a datasheet.
- **Datasheet** — from a component datasheet.
- **Unverified** — not yet measured; listed in `Remaining_Tasks.md`.

---

## 1. What it does

USB handbrakes and shifters are ignored by titles (and consoles) that only
accept Fanatec peripherals. FanaConnect reads the USB devices as a USB host and
re-creates the electrical signals of genuine Fanatec peripherals on the wheel
base's RJ12 ports, so the base reports them as its own.

```mermaid
flowchart LR
  HB[Conspit H3 handbrake<br/>USB HID] --> HUB[USB 2.0 hub]
  SH[Sim-Lab push-pull shifter<br/>USB HID] --> HUB
  HUB --> MAX[MAX3421E<br/>USB host, 3.3V]
  MAX <-- SPI + INT --> MCU[ATmega328P<br/>16MHz, 5V]
  MCU -- D3 PWM 62.5kHz --> RC[RC filter<br/>10k + 100nF]
  RC --> BUF[Unity buffer<br/>MCP6002]
  BUF --> HBP[Handbrake RJ12<br/>pin 5]
  MCU -- pull LOW / release --> SHP[Shifter RJ12<br/>pins 4, 5]
```

Supported inputs (`src/discovery/Device_Discovery_Results.md`):

| Device | VID:PID | Report | Decode |
|---|---|---|---|
| Conspit H3 hydraulic handbrake | `3514:000A` | 64 bytes | `brake = buf[1] \| buf[2] << 8`, 0–4095 |
| Sim-Lab push-pull shifter | `04D8:E75F` | 1 byte | bit 0 = up, bit 1 = down |

---

## 2. Fanatec RJ12 ports (6P6C)

Pin numbers are those of the inline 6P6C breakout used for the measurements.
RJ12 cables exist in straight and reversed wiring — check with a continuity
test which adapter pin reaches base pin 1 before trusting any cable.

| Pin | Shifter port | Handbrake port | Status |
|---|---|---|---|
| 1 | GND | GND | Measured |
| 2 | not connected | not connected on the genuine unit | Measured |
| 3 | Mode select: floating/HIGH = sequential, LOW (to pin 1) = H-pattern | not connected | Measured |
| 4 | Sequential: downshift, switch to GND. H-pattern: analog X (gate) | not connected | Measured |
| 5 | Sequential: upshift, switch to GND. H-pattern: analog Y | Analog brake signal, ~1.4 V rest to ~4.15 V full pull, linear | Measured |
| 6 | +5 V from base, 5.23–5.24 V | +5 V from base, 5.23–5.24 V | Measured (voltage only) |

Genuine handbrake 3.5 mm TRS plug (through Fanatec's adapter cable):
tip = pin 1 (GND), ring = pin 6 (+5 V), sleeve = pin 5 (signal). Measured.

Facts the circuit depends on:

| Fact | Value | Status |
|---|---|---|
| Handbrake input impedance at pin 5 | ≈54 kΩ (52–55 kΩ) | Measured |
| Genuine handbrake noise floor | 8.59 mVpp | Measured |
| Handbrake calibration | sticky; manual 0 %/100 % persists | Measured |
| Shift lines | plain switch to GND, no analog component | Measured |
| H-pattern voltages | tables in Verified Findings §3.5 | Measured |
| Pull-up value and LOW threshold on shifter pins 3/4/5 | — | **Unverified** |
| Current available from pin 6 | — | **Unverified** |
| Pedal port pinout | — | **Unverified** |

---

## 3. Circuit (Rev A, final)

### 3.1 Controller pin assignment

| Nano pin | Net | Goes to |
|---|---|---|
| D3 (OC2B) | `HB_PWM` | 10 kΩ → filter node |
| D9 | `MAX_INT` | module INT |
| D10 | `MAX_SS` | module SS |
| D11 | `MOSI` | module MOSI |
| D12 | `MISO` | module MISO |
| D13 | `SCK` | module CLK |
| A3 | `SHIFT_UP` | 220 Ω → shifter RJ12 pin 5 |
| A5 | `SHIFT_DOWN` | 220 Ω → shifter RJ12 pin 4 |
| A1 | reserved (`SEL`) | not wired; shifter RJ12 pin 3 left open = sequential |
| 5V | `+5V` | module VBUS, MCP6002 VDD |
| 3V3 | `+3V3` | module VCC and MAX_RST |
| GND | `GND` | module GND, MCP6002 VSS, RJ12 pin 1 on both ports |
| D0/D1 | serial | USB debug, 115200 baud |

D3 is the only usable high-frequency PWM pin: D9–D13 belong to the USB host,
and D5/D6 share Timer0 with `millis()`.

### 3.2 Handbrake output stage

```
                 10 kΩ        filter node          MCP6002 (A)         100 Ω
 D3 (PWM) ─────/\/\/\─────┬────────────────── +IN ─┐
                          │                        ├── OUT ──┬──/\/\/\── RJ12-HB pin 5
                        100 nF              ┌─ −IN ┘         │
                          │                 └────────────────┘
                         GND
 MCP6002: VDD = +5V, VSS = GND, 100 nF across VDD/VSS at the chip.
 Unused half (B): −IN tied to OUT, +IN tied to GND.
```

| Item | Value | Status |
|---|---|---|
| PWM | Timer2 fast PWM, no prescaler: 16 MHz / 256 = 62.5 kHz | Derived |
| Filter | 10 kΩ + 100 nF, corner ≈159 Hz, τ = 1 ms | Derived |
| Predicted ripple | ≈16 mVpp at rest, ≈11 mVpp at full pull (peak-to-peak, ΔV = Vs·D(1−D)·T/RC); ≈8 mV peak at 50 % duty. Genuine unit: 8.59 mVpp | Derived / Measured |
| Buffer | MCP6002, rail-to-rail in/out, 1.8–6 V single supply | Datasheet |
| Output resistor | 100 Ω — isolates cable capacitance; 0.2 % error into 54 kΩ | Derived |

**Why the buffer is now part of the design rather than optional.** Without it
the 54 kΩ base input loads the 10 kΩ filter to 84.4 %, so the firmware has to
ask the filter for 4.92 V to deliver 4.15 V. A Nano on USB power does not have
a 4.92 V rail (its USB input goes through a series diode; expect roughly
4.6–4.7 V — *measure yours*), so the top of the range cannot be reached.
With the buffer, 4.15 V needs only a rail above about 4.2 V.

**The output is ratiometric to the 5 V rail.** PWM high level = the rail, so a
different supply shifts every voltage by the same ratio. Measure the rail under
load, set `VCC_MV` in the firmware, and keep using the same supply; the base's
calibration then stays valid. Duty values the firmware computes:

| Rail (`VCC_MV`) | Buffered rest / full | Unbuffered rest / full |
|---|---|---|
| 5000 | 71 / 212 | 85 / 251 |
| 4650 | 77 / 228 | 91 / 255 (clipped — delivers ≈3.9 V) |

Fallback if the MCP6002 is not on hand: wire the filter node straight to
pin 5 and build with `HB_BUFFERED 0`. It works, with a reduced top end on a
low rail; the base's calibration absorbs it.

### 3.3 Shifter output stage

```
 A3 ──/\/\/\── RJ12-SH pin 5 (UP)        A5 ──/\/\/\── RJ12-SH pin 4 (DOWN)
      220 Ω                                   220 Ω
```

The pin is `INPUT` (released; the base's pull-up holds the line HIGH) or
`OUTPUT LOW` (pressed). It is never driven HIGH. One pull of the lever gives
one LOW period that lasts as long as the lever is held, minimum 50 ms, followed
by at least 100 ms released.

The series resistor was 1 kΩ in earlier drafts, justified by a "10–50 kΩ
pull-up" figure that was never measured. 220 Ω keeps the LOW level close to
the genuine switch's hard short while still limiting a fault to about 24 mA.
Measuring the pull-up is an open task.

### 3.4 MAX3421E module ("UHS mini v2.0" breakout)

| Module pin | Wire to | Notes |
|---|---|---|
| VCC | Nano 3V3 | **Never 5 V.** Absolute maximum is 4 V (Datasheet); 5 V destroyed a module on 2026-07-22 |
| MAX_RST | module VCC (3.3 V) | must not float; the library does not drive it |
| VBUS | Nano 5V | powers the USB device; a soldered joint, not a header contact |
| GND | Nano GND | |
| SS / MOSI / CLK | D10 / D11 / D13 | see level note |
| MISO / INT | D12 / D9 | |

Notes:

- **VBUS trace.** On the off-brand module used here, VBUS was bridged to the
  3.3 V rail by an onboard trace; devices enumerated only after that trace was
  cut and a wire soldered from Nano 5V to the USB socket's VCC pin. Check for
  ~5 V on the USB socket before plugging a device in. *(From bench notes after
  the last repo update — confirm against your board.)*
- **Logic levels.** The Nano drives SS/MOSI/SCK at 5 V, and the MAX3421E's
  logic pins are rated to VL + 0.3 V ≈ 3.6 V (Datasheet). The prototype has
  been running like this, but it is outside the rating. For anything
  long-lived, add a divider on each of the three lines (1 kΩ in series, 2 kΩ to
  GND). Rev B uses proper level shifting.
- **Two devices.** Use a self-powered USB 2.0 hub between the module and the
  two devices.

### 3.5 Power (Rev A)

USB into the Nano powers everything. **RJ12 pin 6 is left unconnected on both
ports** — base power needs a measured current budget and protection against
two 5 V sources meeting, and is handled properly on Rev B.

---

## 4. Wiring diagram (Rev A)

```mermaid
flowchart LR
  subgraph NANO[Arduino Nano]
    D3; D9; D10; D11; D12; D13; A3; A5; V5[5V]; V33[3V3]; G[GND]
  end
  subgraph MOD[MAX3421E module]
    INT; SS; MOSI; MISO; CLK; VBUS; VCC; RST[MAX_RST]; MG[GND]
  end
  subgraph OUT[Handbrake output]
    R1[10k] --> N((node)) --> OP[MCP6002 A<br/>unity] --> R2[100R]
    N --- C1[100nF to GND]
  end
  subgraph HBJ[Handbrake RJ12]
    HB5[pin 5]; HB1[pin 1]
  end
  subgraph SHJ[Shifter RJ12]
    SH5[pin 5 UP]; SH4[pin 4 DOWN]; SH1[pin 1]
  end
  D9 --- INT; D10 --- SS; D11 --- MOSI; D12 --- MISO; D13 --- CLK
  V5 --- VBUS; V33 --- VCC; V33 --- RST; G --- MG
  D3 --> R1; R2 --> HB5
  A3 -- 220R --> SH5; A5 -- 220R --> SH4
  G --- HB1; G --- SH1
```

RJ12 pins 2, 3 and 6 are unconnected on both ports.

---

## 5. Bill of materials (Rev A)

| Qty | Part | Notes |
|---|---|---|
| 1 | Arduino Nano, ATmega328P | CH340 clone with old bootloader confirmed working |
| 1 | MAX3421E "UHS mini v2.0" module | VBUS trace modified, §3.4 |
| 1 | MCP6002 (DIP-8) | handbrake buffer |
| 1 | 10 kΩ resistor | filter |
| 1 | 100 Ω resistor | buffer output |
| 2 | 220 Ω resistor | shift lines |
| 2 | 100 nF ceramic capacitor | filter (2A104K), op-amp decoupling |
| 6 | 1 kΩ ×3, 2 kΩ ×3 resistors | optional SPI level dividers |
| 2 | RJ12 6P6C jack or breakout | shifter, handbrake |
| 2 | RJ12 6P6C cable | to the base |
| 1 | Self-powered USB 2.0 hub | two devices at once |
| 1 | USB cable + 5 V supply | power |
| 1 | Perfboard, wire, enclosure | |

Rejected for the buffer: TL082 and LF356N — both need far more than a single
5 V supply.

---

## 6. Firmware

`src/firmware/FanaConnect_Firmware/` — one sketch for both revisions
(`FANACONNECT_BOARD`). Requires the USB Host Shield Library 2.0.

| Setting | Default | Meaning |
|---|---|---|
| `FANACONNECT_BOARD` | `BOARD_PROTOTYPE` | `BOARD_PCB_REV_B` for the custom PCB |
| `HB_BUFFERED` | 1 | 0 = bare RC filter, duty compensated for the 54 kΩ load |
| `VCC_MV` | 5000 | measured 5 V rail in millivolts |
| `SHIFT_PULSE_MS` / `SHIFT_GAP_MS` | 50 / 100 | minimum LOW time / minimum released time |

Behaviour: handbrake axis maps linearly to the rest–full duty range and falls
back to rest when the handbrake disconnects; each shifter press produces
exactly one shift; a disconnected shifter releases both lines.

---

## 7. Design rules

- Never drive a Fanatec input HIGH; pull LOW or release.
- Handbrake output priorities: repeatability, then monotonicity, then
  linearity, then matching 1.4–4.15 V exactly (Verified Findings §4.1).
- Never tie two 5 V sources together (USB and base pin 6).
- Output a clean linear handbrake signal; do not imitate the auto-calibration
  dead zone (it is the base's doing, Verified Findings §2.4).

## 8. References

- USB Host Shield Library 2.0 — https://github.com/felis/USB_Host_Shield_2.0
- Fanatec pinout wiki (external, cross-checked where marked Measured) —
  https://github.com/FendtXerion3800/Fanatec-Pinout/wiki
- MAX3421E, ATmega328P and MCP6002 datasheets
