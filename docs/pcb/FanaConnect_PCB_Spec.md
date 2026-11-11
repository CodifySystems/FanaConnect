# FanaConnect Rev B — Custom PCB Specification

Design brief for Diode Computers (build.diode.computer: description + block
diagram). It describes an integrated version of the proven Rev A prototype
(`../Design.md`) with an onboard USB hub and the hardware for two planned
features: H-pattern shifter emulation and a pedal output.

Status: specification, not yet a schematic. Part numbers are suggestions
("or equivalent") unless marked **required**.

---

## 1. Summary

A USB-host adapter that reads up to three USB HID sim-racing devices
(handbrake, shifter, pedals) and reproduces the electrical signals of genuine
Fanatec peripherals on three RJ12 (6P6C) jacks that plug into a Fanatec wheel
base.

- MCU: ATmega328P, 5 V, 16 MHz, Arduino-compatible (existing firmware).
- USB host: MAX3421E (SPI), feeding a USB 2.0 hub with three USB-A ports.
- Outputs: one PWM-derived analog channel (handbrake), two open-drain switch
  outputs (sequential shifter), five DAC analog channels (H-pattern X/Y, three
  pedal axes), one mode-select line.
- Power: USB-C 5 V, or optionally the wheel base's 5 V through a jumper.
- Quantity: prototype run (5 boards). Hobby/open-source project.

![Block diagram](FanaConnect_RevB_Block_Diagram.png)

```mermaid
flowchart LR
  subgraph PWR[Power]
    USBC[USB-C 5V in<br/>CC 5.1k, fuse] --> MUX[Priority mux<br/>no back-feed]
    VB[Base +5V from RJ12 pin 6<br/>via JP1/JP2, default open] --> MUX
    MUX --> V5[+5V_SYS] --> LDO[3.3V LDO] --> V33[+3V3]
  end
  subgraph USBH[USB host]
    A1p[USB-A 1] --> HUB[USB 2.0 hub IC]
    A2p[USB-A 2] --> HUB
    A3p[USB-A 3] --> HUB
    HUB --> MAX[MAX3421E]
    SW[Per-port 500mA<br/>power switches] -.-> A1p & A2p & A3p
  end
  MAX <-- SPI/INT via 5V-3.3V level shift --> MCU[ATmega328P-AU<br/>16MHz, 5V]
  USBC -- D+/D- --> UART[USB-UART<br/>auto-reset] <--> MCU
  MCU -- D3 PWM --> RC[10k + 100nF] --> BUF[Rail-to-rail<br/>unity buffer] --> JHB[J_HB RJ12<br/>handbrake]
  MCU -- I2C --> DAC[8-ch DAC<br/>buffered, VDD ref]
  MCU -- A3, A2 --> FET[2x N-FET<br/>open drain] --> JSH[J_SH RJ12<br/>shifter]
  MCU -- A1 HPAT_EN --> SEL[N-FET SEL +<br/>2x analog switch]
  DAC -- X, Y --> SEL --> JSH
  DAC -- 3 ch --> PATCH[Patch field] --> JAUX[J_AUX RJ12<br/>pedals, future]
```

---

## 2. Verified electrical facts about the wheel base

Measured on genuine hardware (`../analysis/FanaConnect_Verified_Findings.md`).

| Item | Value |
|---|---|
| RJ12 pin 1 | GND |
| RJ12 pin 6 | +5.23 to +5.24 V from the base (current budget **not measured**) |
| Handbrake port pin 5 | analog input, ≈54 kΩ input impedance; genuine signal 1.4 V (rest) to 4.15 V (full), linear, 8.6 mVpp noise |
| Shifter port pin 3 | mode: open/HIGH = sequential, shorted to GND = H-pattern |
| Shifter port pins 4, 5 (sequential) | downshift / upshift: momentary switch to GND, base provides pull-up |
| Shifter port pin 4 (H-pattern) | analog X, 0.37 V to 2.65 V across five gates |
| Shifter port pin 5 (H-pattern) | analog Y, 0.014 V / 2.07 V / 3.27 V |

Not measured: pull-up values on shifter pins, input impedance of shifter pins
in H-pattern mode, the pedal port pinout and levels.

---

## 3. Requirements

### 3.1 Power

- **USB-C receptacle** (USB 2.0), 5.1 kΩ pull-downs on CC1 and CC2, input fuse
  or eFuse rated for 2.5 A, TVS on VBUS.
- **Base power option:** RJ12 pin 6 of J_HB and of J_SH each pass through a
  normally-open solder jumper (JP1, JP2) into the power mux. Each base input
  is current-limited (resistor-set, 500 mA placeholder).
- **Power mux:** USB-C has priority when present. No current may flow from
  USB-C into a base pin, from a base pin into USB-C, or between the two base
  pins, in any state including adapter unpowered.
- Rails: `+5V_SYS` (mux output), `+3V3` (LDO, ≥300 mA) for the MAX3421E, hub
  and level shifters.
- `+5V_SYS` powers the MCU, op-amp and DAC. The analog outputs are ratiometric
  to it, so keep it quiet: separate filtered branch (ferrite + capacitor) for
  MCU AVCC, DAC and op-amp, kept away from the USB port switches.
- Budget: three ports × 500 mA + ≈150 mA board.

### 3.2 MCU

- **ATmega328P-AU** (TQFP-32) **required**, 16 MHz crystal, VCC = `+5V_SYS`,
  brown-out at 4.3 V, Arduino Nano–compatible bootloader (Optiboot, 115200).
  *Under review:* a move to an ESP32-S3 module is being researched; see
  [MCU_Research.md](MCU_Research.md). Until that is decided, this section stands.
- Reset: 10 kΩ pull-up, tactile button, auto-reset from the USB-UART DTR
  through 100 nF.
- 2×3 ISP header (shared SPI bus, see 3.3).
- USB-UART bridge (CH340C, CP2102N or equivalent) on the USB-C data pair, to
  D0/D1.

### 3.3 USB host

- **MAX3421E required** (firmware uses the USB Host Shield Library 2.0),
  12 MHz crystal, VCC = VL = `+3V3`, host mode.
- RES# pulled up to `+3V3` (RC delay); also brought to a test pad.
- **Level translation is required.** SCK, MOSI, SS: 5 V → 3.3 V (absolute
  maximum on these pins is VL + 0.3 V). MISO, INT: 3.3 V → 5 V with valid
  5 V-CMOS high levels. The MISO translator output must be high-impedance when
  SS is high, and SS needs a pull-up, so the ISP header works while the
  MAX3421E is on the bus.
- MAX3421E D+/D− → upstream port of the hub.

### 3.4 Hub and device ports

- USB 2.0 hub controller with at least three downstream ports (USB2514B,
  CH334 or equivalent). Devices are full-speed or low-speed HID; the host is
  full-speed only.
- **Three USB-A receptacles** (J_USB1–3). An unused fourth hub port may go to
  an unpopulated header.
- Each port: 500 mA current-limited power switch from `+5V_SYS`, ≥120 µF bulk
  capacitance, ESD protection on D+/D−. Fault outputs wire-ORed to MCU D2.

### 3.5 Handbrake output — J_HB

Same circuit as the prototype. The 10 kΩ, 100 nF and 100 Ω values are the
design values and are confirmed on the prototype's scope test before ordering;
use 0603 or larger parts here and on the shifter series resistors so they can
be changed by hand.

```
D3 ──10k──┬──────────── +IN ─┐
          │                  ├─ OUT ──┬── 100R ── HB_AOUT ── J_HB pin 5
        100nF          ┌ −IN ┘        │
          │            └──────────────┘
         GND     (1 MΩ from filter node to GND so the output is defined in reset)
```

- Op-amp: rail-to-rail input and output, single 5 V supply, output to within
  50 mV of the rail into 50 kΩ (MCP6002 or equivalent).
- Required output range at J_HB pin 5: 1.2 V to 4.3 V into 54 kΩ.
- `HB_AOUT` also to MCU A6 through 10 kΩ (read-back).
- TVS on pin 5.

### 3.6 Shifter outputs — J_SH

- **Sequential:** pins 4 (down) and 5 (up) each pulled to GND by an N-MOSFET
  (2N7002 or equivalent) through 47 Ω. Gates driven by MCU A2 (down) and A3
  (up), active high, 100 kΩ gate pull-downs.
- **Mode select:** pin 3 pulled to GND by an N-MOSFET, gate = `HPAT_EN`
  (MCU A1), 100 kΩ pull-down.
- **H-pattern:** DAC channel X → analog switch → pin 4; DAC channel Y → analog
  switch → pin 5. Switches closed only when `HPAT_EN` is high; 100 Ω series
  after each DAC output.
- When `HPAT_EN` is low, in reset, or with the adapter unpowered, pins 3, 4
  and 5 must see only the off MOSFETs and off switches (high impedance, no
  clamping to an unpowered rail).
- TVS on pins 3, 4, 5.

### 3.7 DAC

- 8-channel, ≥10-bit, I²C, buffered voltage outputs, reference = supply
  (ratiometric to `+5V_SYS`), outputs able to drive 5 kΩ (DAC53608 or
  equivalent; two quad parts are acceptable).
- I²C on MCU A4 (SDA) / A5 (SCL), 4.7 kΩ pull-ups to `+5V_SYS`, plus a 4-pin
  expansion header (GND, 5 V, SDA, SCL).
- Channels: 0 = HP_X, 1 = HP_Y, 2–4 = PED_A/B/C, 5–7 = spare, to test pads.

### 3.8 Pedal / auxiliary output — J_AUX

The Fanatec pedal port has not been measured, so nothing is hard-wired.

- Third RJ12 jack. Its six pins go to one row of a 2×6 patch field (2.54 mm
  header footprint, unpopulated). The opposite row carries: GND, PED_A, PED_B,
  PED_C, GND, and `VBASE_AUX` (a test pad only, no connection to the power
  mux).
- TVS on all six jack pins. Silkscreen: "AUX — pinout unverified".

### 3.9 Indicators and access

- LEDs: power, handbrake connected (D4), shifter connected (D5), status (D6).
- Test pads: `+5V_SYS`, `+3V3`, GND ×2, filter node, `HB_AOUT`, J_SH pins
  3/4/5, all DAC channels, MAX_INT, RES#, UART TX/RX.
- Spare MCU pins D7, D8, A0, A7 to a header.

---

## 4. MCU pin map

Arduino names; chosen so the existing firmware runs with only its board
switch changed.

| Pin | Net | Direction | Notes |
|---|---|---|---|
| D0 / D1 | UART RX / TX | in / out | USB-UART |
| D2 | `USB_FAULT_N` | in | open-drain, pulled up |
| D3 | `HB_PWM` | out | Timer2 OC2B, 62.5 kHz |
| D4, D5, D6 | LEDs | out | |
| D7, D8 | spare | — | header |
| D9 | `MAX_INT` | in | level-shifted |
| D10 | `MAX_SS` | out | level-shifted, pull-up |
| D11 / D12 / D13 | MOSI / MISO / SCK | — | level-shifted; ISP header |
| A0 | spare | — | header |
| A1 | `HPAT_EN` | out | high = H-pattern; pull-down |
| A2 | `SHIFT_DOWN` | out | FET gate; pull-down |
| A3 | `SHIFT_UP` | out | FET gate; pull-down |
| A4 / A5 | SDA / SCL | — | DAC, expansion |
| A6 | `HB_AOUT` read-back | analog in | |
| A7 | spare | analog in | header |

## 5. Connectors

RJ12 pin numbers follow the convention in `../Design.md` §2: with a
straight-through cable, jack pin 1 here must reach the base's GND pin. **Diode:
please state in the design review which physical contact you take as pin 1 so
it can be checked against the measurement breakout before fabrication.**

| Ref | Type | Pin 1 | Pin 2 | Pin 3 | Pin 4 | Pin 5 | Pin 6 |
|---|---|---|---|---|---|---|---|
| J_HB | RJ12 6P6C | GND | NC (solder jumper to GND, open) | NC | NC | `HB_AOUT` | `VBASE_HB` → JP1 |
| J_SH | RJ12 6P6C | GND | NC | `SEL` | `SH_DN` / X | `SH_UP` / Y | `VBASE_SH` → JP2 |
| J_AUX | RJ12 6P6C | patch | patch | patch | patch | patch | patch |

| Ref | Type | Purpose |
|---|---|---|
| J_PWR | USB-C receptacle | 5 V in, programming, serial |
| J_USB1–3 | USB-A receptacle | devices |
| J_ISP | 2×3, 2.54 mm | bootloader |
| J_I2C | 1×4, 2.54 mm | expansion |

## 6. Mechanical

- Target outline about 90 × 60 mm or smaller; 2 or 4 layers at Diode's
  discretion. Four M3 mounting holes.
- USB-A ports together on one edge; the three RJ12 jacks together on the
  opposite edge; USB-C on a third edge.
- Jacks, LEDs and the reset button labelled on the silkscreen; board name,
  revision and the J_HB / J_SH / J_AUX names legible with cables fitted.
- Keep the PWM filter, op-amp and DAC away from the hub, crystals and port
  power switches; solid ground plane.

## 7. Firmware compatibility constraints

These are what make the board a drop-in for the existing code — please do not
change them without flagging it:

1. ATmega328P at 16 MHz and 5 V (PWM frequency and filter are derived from it).
2. MAX3421E on hardware SPI with SS = D10 and INT = D9.
3. Handbrake PWM on D3 into 10 kΩ + 100 nF.
4. A4/A5 reserved for I²C; shift outputs on A2/A3, active high.

## 8. Open questions for the design review

1. Would a precision reference for the DAC and a referenced handbrake stage be
   worth it, given the top priority is that the same input always produces the
   same output voltage, and USB-C supplies vary from 4.75 to 5.25 V?
2. Preferred hub controller and port switch for in-house stock.
3. Whether the base-power inputs need more than a current limit and an ideal
   diode, given the base's supply capability is unknown.

## 9. What must be confirmed on the prototype before ordering

See `../Remaining_Tasks.md`, section A. In short: both USB devices working at
once through a hub on a MAX3421E, the buffered handbrake stage calibrating on
a real base, the shifter recognised by the base, and the RJ12 cable
orientation.
