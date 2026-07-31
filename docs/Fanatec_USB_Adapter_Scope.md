# Fanatec USB Adapter - Project Review & Implementation Scope

**Project:** USB Handbrake & Sequential Shifter to Fanatec Base Adapter  
**Target Hardware:** Arduino Nano (ATmega328) + USB Host Shield 2.0 Mini  
**Status:** Firmware implemented, hardware bring-up/bench-test phase (see `.claude/plan/PROJECT_INDEX_AND_QUICKSTART.md` for current status)

> **Verified hardware data available.** The handbrake voltage/pinout figures
> originally in this document were unsourced placeholders written during
> early AI-assisted drafting. They have since been corrected against direct
> DMM/oscilloscope measurement of genuine Fanatec hardware — see
> `docs/analysis/FanaConnect_Verified_Findings.md`, which is the source of
> truth for any figure that conflicts with it below.

---

## 1. PROJECT OVERVIEW

### Objective
Create a USB-to-Fanatec protocol converter that allows unsupported games to recognize USB Handbrake and Sequential Shifter peripherals connected through a Fanatec wheel base (DD1, DD2, CSL DD, etc.).

### Why This Approach?
- Many sim racing titles only support devices directly connected to console/PC
- Games recognize Fanatec peripherals natively but block unknown USB devices
- By converting USB input → Fanatec RJ12 protocol, peripherals appear as native Fanatec devices
- Solution bridges PC and console gaming without requiring game patches

### Key Constraints
✓ Must work on game consoles (PlayStation, Xbox) not just PC  
✓ Hardware must be contained and portable  
✓ Minimal latency for real-time input (sim racing critical)  
✓ Persistent connection through wheel base (no battery swapping)  
✓ Budget-friendly (using on-hand Arduino + Shield)

---

## 2. TECHNICAL ARCHITECTURE

### High-Level Data Flow

```
USB Peripheral 1 (Handbrake)  ┐
USB Peripheral 2 (Shifter)    ├─→  USB Host Shield ──┐
                                (SPI Interface)       │
                                                      └─→ Arduino Nano ─→ GPIO/ADC ──→ RJ12 Connectors
                                                          (ATmega328)      (Pull-up)    (to Fanatec Base)
```

### Power Architecture

```
5V Supply Options:
┌─────────────────────────────────┐
│  Option A: Fanatec Base Directly
│  - Draw 5V from RJ12 pin 6 (handbrake or shifter port)
│  - VERIFIED: +5.23 to +5.24 VDC measured under load on both ports
│    (docs/analysis/FanaConnect_Verified_Findings.md, Section 1)
│  - Most elegant, single-cable integration; no USB power cable needed
│  - Open risk: per-port current budget is NOT yet measured (Verified
│    Findings Section 5) — confirm before relying on this for a build
│
│  Option B: USB Mini Port
│  - Standard 5V/500mA from USB
│  - Requires USB power adapter or host port
│  - Reliable, simple, but adds an external cable/dependency
│
│  Option C: Battery Backup
│  - 3.7V LiPo with boost to 5V
│  - For console play if base power is insufficient
└─────────────────────────────────┘
```

**Status:** Both Option A (Fanatec base RJ12 pin 6) and Option B (USB) are
documented, viable supply paths — see Technical Implementation Section 6 for
the circuit-level detail on each. RJ12 pin 6's voltage is now verified
(~5.23–5.24V), but the current budget it can supply per port is still
unmeasured (Verified Findings Section 5); that measurement is needed before
Option A can be treated as fully validated for the final build. Bench
development can proceed on USB power regardless of which option is chosen
for the finished adapter.

---

## 3. FANATEC PROTOCOL SPECIFICATION

### RJ12 Connector Pinout (6P6C)

#### Shifter Port (Shifter 1 & Shifter 2 - Identical)
```
Pin Layout (view from cable end):
  [1] [2] [3] [4] [5] [6]
   |   |   |   |   |   |
  GND  NC  SEL DWN UP +5V

Pin Functions:
1. GND ...................... Ground (Common reference)
2. NC ........................ Not connected
3. SEL (Selector) ........... Mode Select (HIGH=Sequential, LOW=H-Pattern) —
                                 VERIFIED against genuine hardware 2026-07-30
4. DWN (Down/Reverse) ....... Sequential: Shift Down (digital, active LOW).
                                 VERIFIED: becomes an analog X-axis/gate-select
                                 signal in H-Pattern mode — see below.
5. UP (Up) ................... Sequential: Shift Up (digital, active LOW).
                                 VERIFIED: becomes an analog Y-axis/up-down
                                 signal in H-Pattern mode — see below.
6. +5V ....................... 5V Supply (optional but recommended)

Default State (No Connection):
- Pins 3, 4, 5 pulled HIGH to +5V internally
- Pressing button shorts to GND (active LOW logic)

Sequential Shifter Behavior (implemented):
- Pin 3 must stay HIGH (or floating)
- Pin 4: SHORT to GND = Shift Down
- Pin 5: SHORT to GND = Shift Up
- No simultaneous presses (mutually exclusive)

H-Pattern Shifter Behavior (VERIFIED spec, NOT YET IMPLEMENTED):
Shorting Pin 3 to GND switches the base into H-Pattern mode, at which point
Pins 4 and 5 stop being switches and become two independent continuous
analog signals instead — Pin 4 = X-axis/gate select (5 voltage bands
spanning Reverse through Gear 7), Pin 5 = Y-axis/up-down within gate (3
levels). This was measured directly against a genuine H-pattern shifter,
cross-checked against the Fanatec driver's live gear display. Full voltage
tables: docs/analysis/FanaConnect_Verified_Findings.md Section 3.5.
Implementing this is a materially different design from the sequential
GPIO logic above — it needs two PWM+RC analog output stages (same structure
as the handbrake output), not switch-to-GND pulses. See
docs/Fanatec_USB_Adapter_Technical_Implementation.md Section 4, "Future:
H-Pattern Support" for the plan; no firmware/circuit work exists for it yet.
```

#### Handbrake Port (Dedicated, models: DD1, DD2, CSL DD, CSL Elite, Clubsport USB Adapter)
```
Pin Layout:
  [1] [2] [3] [4] [5] [6]
   |   |   |   |   |   |
  GND GND NC  NC  AOUT +5V

Pin Functions:
1. GND ........................ Ground
2. GND ........................ Not used on the genuine unit tested (only 3 of 6
                                  pins are active: 1, 5, 6); wiring it as a second
                                  ground is harmless and kept for compatibility.
3. NC ......................... Not connected
4. NC ......................... Not connected
5. AOUT (Analog Out) ......... VERIFIED ~1.4V (rest) to ~4.15V (full pull) analog
                                  signal, measured directly from a genuine handbrake.
                                  Underlying sensor/base response is linear across
                                  full travel. See docs/analysis/FanaConnect_Verified_Findings.md
                                  Section 2 for full measurement detail.
6. +5V ........................ VERIFIED +5.23 to +5.24 VDC supply (measured under load)

Analog Calibration:
- Wheelbase AUTO-CALIBRATES on startup (first full pull after connection)
- VERIFIED behavior: auto-cal can pick a "0%" reference slightly above the true
  rest voltage, which looks like a small dead-zone in the driver's reported
  curve near 0% — this is a calibration artifact, not a hardware deadzone.
- Manual calibration (explicitly setting 0%/100% in the driver) resolves this
  and persists across power cycles and switching back to Auto mode.
- Design priority for the adapter's output: repeatability and monotonicity
  matter far more than hitting the exact 1.4V/4.15V figures — manufacturing
  variance means these are a target, not a strict spec. See Verified Findings
  Section 4.1.
```

**Previously fabricated and now removed:** earlier drafts of this document
claimed a "0.4V–5.0V" range, a "minimum voltage: 0.4V required at rest, else
recalibration triggers" rule, and current limits described as "verified by
manufacturer." None of that was ever sourced from real measurement or
documentation — it has been replaced above with the measured 1.4V–4.15V
figures. The actual per-port current budget is still **not measured** (see
Verified Findings Section 5).

### Key Electrical Characteristics

| Parameter | Specification |
|-----------|--------------|
| **Input Impedance (Digital)** | High impedance pull-up (~10-50kΩ) |
| **Input Impedance (Analog)** | **VERIFIED ≈54kΩ** (Verified Findings Section 4.2.1) — comparable to the adapter's own 10kΩ filter resistor, so it forms a real ~84.4% voltage divider. No hardware buffer used; compensated in firmware's PWM duty targets instead. |
| **Analog Resolution** | ~8-bit effective (Fanatec's ADC) |
| **Input Voltage Range** | 0V-5V absolute max; **verified usable/calibration range ~1.4V-4.15V** on the genuine handbrake tested |
| **Supply Current** | Not yet measured (open item — see Verified Findings Section 5) |
| **Supply Voltage (Pin 6)** | **VERIFIED +5.23 to +5.24 VDC** measured under load, both handbrake and shifter ports |
| **Connector Type** | RJ12 6P6C (same as telephone jack) |
| **Debouncing** | Wheelbase handles in firmware (~20ms typical) |

---

## 4. HARDWARE DESIGN

### Arduino Nano Pin Mapping

```
ATmega328 Pinout (Arduino Nano):
                    ┌─────────────┐
        +5V ────────│ VCC    GND  │────── GND
        GND ────────│ GND    RAW  │
                    │ RST    TX   │
                    │ RX     RX   │
                    │ A0     A1   │────── Shifter Select (digital, unused/floating)
                    │ A2     A3   │────── Shifter Up (digital)
                    │ A4     A5   │────── Shifter Down (digital)
                    │ A6     A7   │
                    │             │
                    │ D3 (Timer2) │────── Handbrake PWM output (see below)
                    │             │
                    │ USB Shield  │
                    │ (SPI Pins)  │
                    │ MOSI: D11   │
                    │ MISO: D12   │
                    │ SCK:  D13   │
                    │ SS:   D10   │
                    │ INT:  D9    │
                    │             │
                    │ Serial:     │
                    │ TX:   D1    │
                    │ RX:   D0    │
                    └─────────────┘
```

**Correction:** earlier drafts of this document routed the handbrake signal
through A0 as an ADC input reading a physical potentiometer. That doesn't
match this project's actual architecture: the adapter reads brake pressure
from a **USB HID handbrake over the USB Host Shield**, then *generates* the
matching analog level for the Fanatec base — it never reads an analog sensor
of its own. A0 also has no timer and cannot produce PWM. The implemented
firmware (`src/firmware/FanaConnect_Firmware`) drives the handbrake output on
**D3 (Timer2/OC2B)** instead.

### Pin Assignment Details

**USB Host Shield (SPI Interface - FIXED)**
- D10: SS (Slave Select)
- D11: MOSI (Master Out, Slave In)
- D12: MISO (Master In, Slave Out)
- D13: SCK (Serial Clock)
- D9: INT (Interrupt from MAX3421E)

**Fanatec Shifter Output (Digital, Sequential mode — implemented)**
- A1: Pin 3 (Mode Select) - left as INPUT/floating; base's internal pull-up holds it HIGH = sequential mode (VERIFIED). Would need to be driven LOW to enable H-Pattern mode — see H-Pattern note above.
- A3: Pin 5 (Shift Up) - Drive LOW to signal shift up, release to INPUT
- A5: Pin 4 (Shift Down) - Drive LOW to signal shift down, release to INPUT
- GND: Pin 1 (Common ground)
- +5V: Pin 6 (power, see Power Architecture above)

**Fanatec Handbrake Output (Analog, generated by the adapter)**
- D3: Pin 5 (Analog brake signal) - PWM (Timer2, ~62.5kHz) through a 10kΩ+100nF RC filter, targeting the verified **~1.4V-4.15V** range
- GND: Pin 1 (Common ground; Pin 2 optional, not required on the genuine unit tested)
- +5V: Pin 6 (power, see Power Architecture above)

### Connector Assembly

**RJ12 Connectors (6-pin telephone jacks)**

```
Standard RJ12 Wire Color Convention (optional):
Shifter Port (to Fanatec base):
  Pin 1 (GND):     BLACK
  Pin 2 (NC):      RED
  Pin 3 (SEL):     GREEN
  Pin 4 (DWN):     YELLOW
  Pin 5 (UP):      BLUE
  Pin 6 (+5V):     WHITE

Handbrake Port (to Fanatec base):
  Pin 1 (GND):     BLACK
  Pin 2 (GND):     RED   (optional; only pins 1, 5, 6 are active on the genuine unit tested)
  Pin 3 (NC):      GREEN
  Pin 4 (NC):      YELLOW
  Pin 5 (AOUT):    BLUE
  Pin 6 (+5V):     WHITE

Wiring to Arduino:
Shifter:
  Pin 1 → Arduino GND
  Pin 3 → not wired (left floating; base's own pull-up holds Sequential mode)
  Pin 4 → Arduino A5 (through 1k resistor + optional debounce cap)
  Pin 5 → Arduino A3 (through 1k resistor + optional debounce cap)
  Pin 6 → Arduino +5V (see Power Architecture above)

Handbrake:
  Pin 1 → Arduino GND
  Pin 6 → Arduino +5V (see Power Architecture above)
  Pin 5 → Arduino D3 through the RC filter below (NOT a direct/A0 connection)
```

### Electronic Design Considerations

**Digital Output (Shifter Buttons)**
```
Nano Output (A3, A5) → [1kΩ R] → RJ12 Pin
                        ↓
                      GND (when LOW)
                      
Behavior:
- Arduino GPIO set OUTPUT, LOW  → Pin shorts to GND  ✓
- Arduino GPIO set INPUT (float)  → Pin pulled HIGH by Fanatec  ✓
- Arduino GPIO set HIGH        → Pin goes HIGH (conflict potential)
  
Best Practice: Use INPUT_PULLUP internally, drive LOW to signal, INPUT to release
```

**Analog Output (Handbrake Brake Level)**

The Arduino *generates* this signal — brake pressure arrives digitally over
USB (HID report from the USB handbrake), and the Nano converts it to the
matching analog level for the Fanatec base. There is no analog sensor wired
to the Nano itself.

```
D3 (Timer2 PWM, ~62.5kHz) ──[10kΩ]──┬──→ RJ12 Pin 5 (AOUT)
                                      │
                                    100nF ──→ GND
                                      │
                                (smoothed to ~1.66V-4.92V DC, unloaded)

- R=10kΩ, C=100nF (2A104K): corner frequency ≈159Hz
- Predicted output ripple at 62.5kHz carrier: ~8.1mVpp, closely matching the
  genuine handbrake's own measured noise floor (~8.6mVpp)
- No hardware impedance-matching/buffer is used. The Fanatec input impedance
  was directly measured at ≈54kΩ (Key Electrical Characteristics table
  above) — comparable to this 10kΩ resistor, so it forms a real ~84.4%
  voltage divider. Rather than buffer it in hardware, firmware duty targets
  are pre-compensated (`HB_DUTY_MIN`=85, `HB_DUTY_MAX`=251) so the filter's
  unloaded ~1.66V-4.92V output actually **delivers** the verified
  ~1.4V-4.15V once connected to the base. Leaves little PWM headroom at the
  top end — see the caution in Verified Findings Section 4.2.1. An MCP6002
  unity-gain buffer is a documented future option if that proves too tight.
- VERIFIED against real hardware measurement; see
  docs/analysis/FanaConnect_Verified_Findings.md Sections 2.7 and 4.2.1,
  which includes the oscilloscope capture (docs/analysis/handbrake-signal.png)
  the 8.6mVpp noise-floor figure was measured from
```

**Power Distribution**
```
Arduino +5V → USB Shield (requires ~150mA max)
           → Analog circuit / shifter pull-ups (negligible draw)

Fanatec Base 5V Output (RJ12 Pin 6):
- VERIFIED: +5.23 to +5.24 VDC under load, both handbrake and shifter ports
- Available current per port: NOT yet measured — see Power Architecture
  above and Verified Findings Section 5
```

### Wiring Diagram

```
[USB Handbrake] ─────┐
                     │
[USB Shifter]        ├──→ [USB Host Shield] ──SPI─→ [Arduino Nano]
                     │    (MAX3421E)              (ATmega328)
[USB/Base Power] ────┘                              │
                                                    ├─→ D3 ─→ [10k]─┬─→ RJ12 Pin 5 (Handbrake AOUT)
                                                    │              └[100nF]→ GND
                                                    ├─→ A3 ─→ [1k] ─→ RJ12 Pin 5 (Shifter UP)
                                                    ├─→ A5 ─→ [1k] ─→ RJ12 Pin 4 (Shifter DWN)
                                                    │   (A1/Shifter SEL: left floating, unwired)
                                                    └─→ GND ────────→ RJ12 Pin 1 (GND)

[Fanatec Base +5V] ──────────────────────────→ RJ12 Pin 6 (see Power Architecture, Section 2)
```

---

## 5. FIRMWARE ARCHITECTURE

Firmware is implemented — this section previously contained a pre-hardware
architecture sketch, a speculative week-by-week roadmap, and illustrative
example code (using A0 for the handbrake output, among other details that
turned out wrong). All of that is superseded by the real implementation:

- **Firmware:** `src/firmware/FanaConnect_Firmware/FanaConnect_Firmware.ino`
  — HID→Fanatec bridge, handbrake PWM+RC output, sequential shifter GPIO
- **Device discovery:** `src/discovery/Device_Discovery_Results.md` — actual
  VID/PIDs and HID report layouts for the specific USB peripherals used
- **Verified hardware behavior:** `docs/analysis/FanaConnect_Verified_Findings.md`

---

## 6. USB DEVICE IDENTIFICATION

Device discovery is complete. The actual USB peripherals used by this
project, their VID/PIDs, and their full HID report layouts are documented
in `src/discovery/Device_Discovery_Results.md`:

- **Conspit H3 Hydraulic Handbrake** (`0x3514`/`0x000A`) — 12-bit LE brake
  axis in report bytes `[1:2]`
- **Sim-Lab Push-Pull Shifter** (`0x04D8`/`0xE75F`) — 1-byte report, bit 0 =
  up, bit 1 = down

The enumeration sketch used to capture this (`src/discovery/USB_Device_Enumeration_Sketch/`)
and the step-by-step discovery procedure (`src/discovery/USB_Device_Discovery_Guide.md`)
remain in the repo for characterizing any future peripheral (e.g. an
H-pattern shifter, see Section 3).

---

## 7. TESTING & VALIDATION STRATEGY

### Unit Testing (Lab)

```
Test 1: USB Host Shield Communication
├─ Objective: Verify SPI communication with MAX3421E
├─ Method: Run USB Host Shield example sketch
├─ Acceptance: Serial output shows "USB Initialized"
└─ Tools: Arduino IDE Serial Monitor

Test 2: HID Device Enumeration
├─ Objective: Detect and identify connected USB peripherals
├─ Method: Connect handbrake and shifter, run debug sketch
├─ Acceptance: Serial output shows correct VID/PID
└─ Tools: USB analyzer (optional, for detailed HID inspection)

Test 3: GPIO Output Verification
├─ Objective: Confirm Arduino pins drive correctly
├─ Method: Multi-meter on shifter pins, oscilloscope optional
├─ Acceptance: Pin transitions LOW/HIGH as expected (~50ms pulses)
└─ Tools: Multi-meter, LED + resistor for visual confirmation

Test 4: Analog Signal Conditioning
├─ Objective: Verify handbrake signal quality
├─ Method: Drive PWM (D3) across full duty range, measure RC filter output
│  (RJ12 Pin 5) with USB handbrake fully released and fully pulled
├─ Acceptance: ~1.4V-4.15V range maps correctly across USB input range,
│  ripple near the predicted ~8.1mVpp (AC-coupled scope measurement)
└─ Tools: Multi-meter, oscilloscope (AC-coupled for ripple)
```

### Integration Testing (with Fanatec Base)

```
Test 5: Shifter Recognition
├─ Objective: Confirm Fanatec base detects shifter
├─ Method: Connect to wheel base, check settings menu
├─ Acceptance: Shifter appears in Fanatec configuration
└─ Game Check: Manual shift in Assetto Corsa or similar

Test 6: Handbrake Recognition
├─ Objective: Confirm Fanatec base detects handbrake
├─ Method: Connect to wheel base, check settings menu
├─ Acceptance: Handbrake/auxiliary analog appears in inputs
└─ Game Check: Handbrake response in rally game

Test 7: Latency Verification
├─ Objective: Measure input-to-response time
├─ Method: Oscilloscope on USB shifter button + RJ12 output simultaneously
├─ Target: <50ms end-to-end (USB polling + processing + GPIO)
├─ Measurement: From button press to Fanatec pin change
└─ Tools: Oscilloscope (or high-speed camera as alternative)

Test 8: Extended Play Session
├─ Objective: Verify stability over 1+ hour gaming
├─ Method: Realistic sim racing session (Assetto Corsa, iRacing, etc.)
├─ Acceptance: No disconnections, jitter, or data corruption
└─ Monitoring: Serial debug output for errors, USB resets
```

### Acceptance Criteria

| Criteria | Target | Acceptable | Fail |
|----------|--------|-----------|------|
| **Shifter Latency** | <30ms | <50ms | >50ms |
| **Handbrake Latency** | <20ms | <30ms | >30ms |
| **Connection Stability** | 0 dropouts/hr | 0 dropouts/8hrs | >1 dropout |
| **Input Accuracy** | 100% | 99% | <99% |
| **Power Consumption** | <200mA | <250mA | >250mA |
| **Thermal** | <40°C | <50°C | >50°C |

---

## 8. KNOWN CHALLENGES & MITIGATIONS

### Challenge 1: USB Device Variability
**Risk:** Different handbrake and shifter brands use different HID report structures.

**Mitigation:**
- Use HID report parser library (included in USB Host Shield)
- Create abstraction layer for device-specific parsing
- Plan for multiple device support (future-proof)

### Challenge 2: Timing Synchronization
**Risk:** Fanatec base may expect specific pulse timing; too-fast/too-slow signals rejected.

**Mitigation:**
- Start with standard 40-100ms shift pulse (observe real shifter)
- Use microsecond-precise timing (millis() sufficient for 1-2ms accuracy)
- Oscilloscope verification against stock shifter waveforms

### Challenge 3: Power Supply
**Risk:** Whichever 5V source is used (USB or Fanatec base RJ12 pin 6) may not
supply enough current for Arduino + Shield + Fanatec outputs.

**Mitigation:**
- Measure current during worst-case (all devices active) — **not yet done**;
  see Verified Findings Section 5 (the "100-200mA per port" figure previously
  here was an unsourced placeholder, not a measurement)
- RJ12 pin 6 voltage itself is verified stable (~5.23-5.24V under load) on
  both ports; only the current budget remains unmeasured
- Bench-develop on USB power; confirm current draw before committing to
  RJ12-pin-6 power for the final build
- Add soft-start (ramp up supply) to prevent inrush current when switching to
  base power

### Challenge 4: EMI/Noise (SPI vs. Real-Time Signals)
**Risk:** SPI bus (fast switching) couples noise into analog handbrake signal.

**Mitigation:**
- Run analog reference and measurement line separately from SPI ground
- Use the 10kΩ+100nF RC filter on the handbrake PWM output (see Section 4)
- Keep USB shield grounded properly
- Twisted pair for sensitive analog signals

### Challenge 5: Game Console Compatibility
**Risk:** Some consoles may reject inputs if Fanatec base firmware version is old.

**Mitigation:**
- Ensure wheel base firmware is latest before testing
- Test on both PS4/PS5 and Xbox if possible
- Monitor Fanatec forums for known compatibility issues

---

## 9. BILL OF MATERIALS (BoM)

See `docs/schematics/Pinout_Quick_Reference.txt` for the canonical bill of
materials (kept alongside the wiring diagrams it corresponds to, so it
doesn't drift out of sync the way three separate copies did).

---

## 10. REFERENCE DOCUMENTATION

### USB Host Shield Library
- **Repository:** https://github.com/felis/USB_Host_Shield_2.0
- **Examples:** `examples/HID/` directory for HID device parsing
- **Key Classes:** `hiduniversal.h`, `hidboot.h`
- **Documentation:** https://felis.github.io/USB_Host_Shield_2.0/

### Fanatec Pinout Documentation
- **Shifter Specification:** Pins 1,3,4,5,6 (RJ12); pin 3 mode select
  VERIFIED (Section 3); H-Pattern pins 4/5 analog encoding VERIFIED
  (`docs/analysis/FanaConnect_Verified_Findings.md` Section 3.5)
- **Handbrake Specification:** Pins 1,5,6 active (RJ12); analog range
  VERIFIED ~1.4V-4.15V, not the external wiki's generic 0-5V (Section 2)
- **Auto-calibration:** Pull handbrake to max on startup (VERIFIED, Section 2.3-2.4)
- **External reference used for cross-checking:** https://github.com/FendtXerion3800/Fanatec-Pinout/wiki

### Arduino & ATmega328 References
- **Arduino Nano Datasheet:** https://www.arduino.cc/en/uploads/Main/ArduinoNanoManual23.pdf
- **ATmega328P Datasheet:** https://ww1.microchip.com/downloads/en/DeviceDoc/Atmel-7810-automotive-microcontrollers-atmega328p_datasheet.pdf
- **Arduino GPIO:** 40mA per pin, 200mA total per port
- **ADC:** 10-bit, 0-5V reference, ~13µs per conversion

---

**Current status and next steps:** see `.claude/plan/PROJECT_INDEX_AND_QUICKSTART.md`
(actively maintained) rather than a static section here.
