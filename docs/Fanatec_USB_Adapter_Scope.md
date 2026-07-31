# Fanatec USB Adapter - Project Review & Implementation Scope

**Project:** USB Handbrake & Sequential Shifter to Fanatec Base Adapter  
**Target Hardware:** Arduino Nano (ATmega328) + USB Host Shield 2.0 Mini  
**Status:** Pre-Development Planning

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

### Core Software Modules

```
main.ino
├── Initialization
│   ├── USB Host Shield setup (SPI, MAX3421E)
│   ├── Arduino GPIO configuration (outputs, ADC)
│   ├── Serial debug interface (optional)
│   └── Device enumeration (HID devices)
│
├── USB Device Management (hiduniversal.h)
│   ├── Enumerate connected devices
│   ├── Identify Handbrake (VID/PID or usage page)
│   ├── Identify Shifter (VID/PID or usage page)
│   ├── Maintain connection state
│   └── Error recovery
│
├── Handbrake Processing
│   ├── Parse USB HID reports (button/analog values)
│   ├── Map USB axis/buttons to 0-255 range
│   ├── Apply any linearization/calibration
│   ├── Update Arduino A0 analog output via PWM (if needed)
│   │   or direct to ADC if input-only scenario
│   └── Send to Fanatec base at ~100Hz polling
│
├── Shifter Processing
│   ├── Parse USB HID reports (button states)
│   ├── Detect gear change requests (sequential logic)
│   ├── Update Arduino A3/A5 GPIO LOW on shift request
│   ├── Release (float) pins after 50ms pulse
│   └── Prevent double-shifts via debounce/state machine
│
├── Fanatec Protocol Output
│   ├── GPIO write for digital signals (shifter buttons)
│   ├── Analog write for potentiometer signal (handbrake)
│   ├── Timing: Shift pulses 40-100ms, handbrake analog at 10-20ms poll
│   └── Error detection (timeout, loss of signal)
│
└── Optional Features
    ├── Serial debug output (baud rate 115200)
    ├── LED status indicators (connection, activity)
    ├── Configuration via EEPROM (calibration data)
    └── Watchdog timer (safe state on microcontroller hang)
```

### Software Development Roadmap

#### Phase 1: Hardware Bringup (Week 1)
```
☐ Install USB Host Shield library (felis/USB_Host_Shield_2.0)
☐ Test basic USB enumeration with example sketch
☐ Verify MAX3421E SPI communication (with debug output)
☐ Confirm Arduino GPIO output capability
☐ Test analog input from potentiometer on A0
☐ Create simple test sketch: enumerate USB devices, print VID/PID
```

#### Phase 2: HID Device Parsing (Week 2)
```
☐ Integrate hiduniversal.h from USB Host Shield library
☐ Write USB device enumeration code
☐ Implement device identification (Handbrake & Shifter)
  - Document actual VID/PID values for your specific USB peripherals
  - May need to reverse-engineer HID reports if proprietary
☐ Parse HID reports for handbrake (typically: analog axis)
☐ Parse HID reports for shifter (typically: digital buttons for up/down)
☐ Serial debug output showing parsed values in real-time
```

#### Phase 3: Fanatec Output Implementation (Week 3)
```
☐ Write shifter GPIO driver
  - Pulse-driven outputs (HIGH → LOW → floating)
  - Debounce logic (prevent bounce-triggered shifts)
  - Safety: Ensure pins are safe-state on disconnect
☐ Write handbrake analog driver
  - Map USB value (0-255 or 0-1000) → Arduino ADC simulation
  - Option A: Use PWM on PWM-capable pin if needed
  - Option B: Direct GPIO if Fanatec expects digital signal
  - Calibration: determine min/max USB values → 0-5V Fanatec range
☐ Test shifter with actual Fanatec base
☐ Test handbrake with actual Fanatec base
☐ Verify game recognition (check if Fanatec settings see inputs)
```

#### Phase 4: Integration & Optimization (Week 4)
```
☐ Full system integration test
  - USB peripherals connected
  - Arduino Nano connected to Fanatec base
  - Game running with both shifter and handbrake active
☐ Latency measurement (oscilloscope: USB event → GPIO/analog change)
  - Target: <50ms end-to-end latency for shifter
  - Target: <20ms update rate for handbrake
☐ Stress testing (extended play session, button mashing)
☐ Power consumption verification
☐ Code cleanup and documentation
☐ Final calibration (if needed)
```

### Example Code Structure

```cpp
#include <USB.h>
#include <usbhub.h>
#include <hiduniversal.h>

// USB Host Shield
USB Usb;
USBHub Hub1(&Usb);
HIDUniversal HID(&Usb);

// Pin Definitions
const int SHIFTER_UP_PIN = A3;
const int SHIFTER_DOWN_PIN = A5;
const int SHIFTER_SEL_PIN = A1;
const int HANDBRAKE_PIN = A0;

// State Variables
uint8_t currentGear = 0;
uint16_t brakeValue = 0;

void setup() {
  Serial.begin(115200);
  
  // Initialize GPIO
  pinMode(SHIFTER_UP_PIN, INPUT_PULLUP);
  pinMode(SHIFTER_DOWN_PIN, INPUT_PULLUP);
  pinMode(SHIFTER_SEL_PIN, INPUT_PULLUP);
  
  // Initialize USB
  if (Usb.Init() == -1) {
    Serial.println("USB Host Shield initialization failed");
    while(1) delay(1000);
  }
  
  Serial.println("System initialized");
}

void loop() {
  Usb.Task();
  
  // Check if USB devices are connected
  if (HID.isReady()) {
    uint8_t data[8];
    
    // Read HID reports
    if (HID.GetReport(0, HID_REPORT_TYPE_INPUT, data) == 0) {
      
      // Process handbrake (example: analog axis on data[0])
      brakeValue = data[0] * 2; // Convert 0-127 USB → 0-254 Arduino
      
      // Process shifter (example: buttons on data[1])
      processShifterInput(data[1]);
      
      // Send to Fanatec
      updateFanatecOutputs();
    }
  }
  
  delay(10); // ~100Hz polling
}

void processShifterInput(uint8_t buttonByte) {
  // Decode button presses (implementation depends on your USB device)
  // Example: bit 0 = up, bit 1 = down
  if (buttonByte & 0x01) {
    shiftUp();
  }
  if (buttonByte & 0x02) {
    shiftDown();
  }
}

void shiftUp() {
  digitalWrite(SHIFTER_UP_PIN, LOW);    // Activate
  delay(50);                             // Pulse duration
  digitalWrite(SHIFTER_UP_PIN, HIGH);   // Release
}

void shiftDown() {
  digitalWrite(SHIFTER_DOWN_PIN, LOW);
  delay(50);
  digitalWrite(SHIFTER_DOWN_PIN, HIGH);
}

void updateFanatecOutputs() {
  // Handbrake: write analog value (PWM or direct ADC simulation)
  analogWrite(HANDBRAKE_PIN, map(brakeValue, 0, 255, 0, 255));
  
  // Shifter selector: keep HIGH for sequential mode
  digitalWrite(SHIFTER_SEL_PIN, HIGH);
}
```

---

## 6. USB DEVICE IDENTIFICATION

### Critical Information Needed (BEFORE CODE STARTS)

You MUST identify the exact USB devices to know how to parse them:

**For Each USB Peripheral:**
1. **Vendor ID (VID)** - First 4 hex digits of USB descriptor
2. **Product ID (PID)** - Second 4 hex digits
3. **HID Report Structure** - What data bytes contain what values
4. **Update Rate** - How often device sends data

**How to Discover (if not documented):**

```cpp
// Temporary debug sketch to enumerate and inspect devices:
#include <USB.h>
#include <hiduniversal.h>

USB Usb;
HIDUniversal HID(&Usb);

void setup() {
  Serial.begin(115200);
  Usb.Init();
}

void loop() {
  Usb.Task();
  
  if (HID.isReady()) {
    Serial.print("VID: 0x");
    Serial.print(HID.VID, HEX);
    Serial.print(" PID: 0x");
    Serial.println(HID.PID, HEX);
    
    // Read raw HID reports and dump hex
    uint8_t data[64];
    uint16_t len = HID.GetReport(0, HID_REPORT_TYPE_INPUT, data);
    
    Serial.print("Report Length: "); Serial.println(len);
    Serial.print("Data: ");
    for (int i = 0; i < len; i++) {
      Serial.print(data[i], HEX); Serial.print(" ");
    }
    Serial.println();
    delay(500);
  }
}
```

### Handbrake & Shifter Typical Patterns

**USB Handbrake (Generic HID Joystick Interface)**
- Usually: Analog axis (8 or 10 bits) for brake pressure
- Report structure: `[...] [Brake_Value_Low] [Brake_Value_High] [...]`
- Byte order: Little-endian or big-endian (device-specific)

**USB Shifter (Generic HID Joystick/Game Controller)**
- Usually: Multiple buttons (up, down, possibly mode select)
- Report structure: `[Button_Byte]` where bits represent buttons
- Bit mapping: e.g., bit 0 = up shift, bit 1 = down shift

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

### Electronics

| Component | Qty | Estimated Cost | Notes |
|-----------|-----|-----------------|-------|
| Arduino Nano (ATmega328) | 1 | $5-8 | Clone acceptable |
| USB Host Shield 2.0 (Mini) | 1 | $20-25 | Must support SPI |
| RJ12 Connector (6P6C) | 2 | $2-4 | Standard telephone jack, female |
| RJ12 Cable (6-wire) | 2m | $3-5 | For jumpers between connectors |
| 1kΩ Resistor (1/4W) | 4 | $0.35 | For shifter GPIO current limiting |
| 10kΩ Resistor (1/4W) | 1 | $0.10 | Handbrake RC filter series resistor |
| 100nF Capacitor (2A104K, ceramic) | 1 | $0.10 | Handbrake RC filter |
| Micro USB Cable | 1 | $2-3 | For bench development power |
| USB Power Adapter (5V/1A) | 1 | $5-10 | For bench development power |
| **Total (excl. USB devices)** | - | **$38-60** | |

### Optional Components

| Component | Purpose | Cost |
|-----------|---------|------|
| Perfboard/Breadboard | Prototype mounting | $3-5 |
| 3D-printed enclosure | Professional appearance | DIY (filament only: $2-5) |
| Ferrite beads (10x) | EMI filtering | $1-2 |
| Test points/headers | Debug access | $1-2 |
| Power indicator LED + resistor | Status indication | $0.50 |

---

## 10. IMPLEMENTATION TIMELINE

### Week 1: Hardware Setup & Bringup
- [ ] Assemble Arduino Nano + USB Host Shield
- [ ] Prepare RJ12 connectors and cables
- [ ] Flash Arduino with USB Host Shield example
- [ ] Verify USB enumeration of handbrake and shifter
- **Deliverable:** USB device list with VID/PID

### Week 2: HID Parsing & USB Communication
- [ ] Reverse-engineer HID report format for both devices
- [ ] Implement device-specific parsers
- [ ] Serial output showing real-time parsed values
- [ ] Validate handbrake analog range (0-255 or similar)
- [ ] Validate shifter button states
- **Deliverable:** Real-time serial debug showing input values

### Week 3: Fanatec Protocol Implementation
- [ ] Implement GPIO shifter control (pulse logic)
- [ ] Implement analog handbrake output
- [ ] Physical connection to RJ12 connectors
- [ ] Test with actual Fanatec wheel base
- [ ] Verify inputs appear in Fanatec settings
- **Deliverable:** Handbrake and shifter recognized by wheel base

### Week 4: Integration, Testing & Optimization
- [ ] Full system testing with game
- [ ] Latency measurement
- [ ] Extended play testing (1+ hour)
- [ ] Final code cleanup and documentation
- [ ] Enclosure assembly (if desired)
- **Deliverable:** Production-ready firmware and hardware setup

---

## 11. NEXT STEPS

### Immediate Actions (This Week)
1. **Identify USB Peripherals**
   - Connect handbrake via USB to PC
   - Connect shifter via USB to PC
   - Run the enumeration debug sketch
   - Document VID/PID and HID report structure
   - *Do this BEFORE starting main firmware*

2. **Acquire Materials**
   - Order any missing components (RJ12 connectors, resistors)
   - Set up Arduino IDE with USB Host Shield library
   - Prepare breadboard/prototyping area

3. **Create Debug Sketch**
   - Start with `/examples/HID/HIDBoot/HIDBoot.ino` from library
   - Modify to print raw HID reports from connected devices
   - Understand report format before writing drivers

### Success Criteria for This Phase
- ✓ USB devices enumerate and print VID/PID
- ✓ HID reports readable in serial monitor
- ✓ Handbrake analog value tracking visually correct
- ✓ Shifter button presses visible in report data

---

## 12. REFERENCE DOCUMENTATION

### USB Host Shield Library
- **Repository:** https://github.com/felis/USB_Host_Shield_2.0
- **Examples:** `examples/HID/` directory for HID device parsing
- **Key Classes:** `hiduniversal.h`, `hidboot.h`
- **Documentation:** https://felis.github.io/USB_Host_Shield_2.0/

### Fanatec Pinout Documentation
- **Shifter Specification:** Pins 1,3,4,5,6 (RJ12, sequential mode)
- **Handbrake Specification:** Pins 1,2,5,6 (RJ12, analog 0-5V)
- **Auto-calibration:** Pull handbrake to max on startup
- **Source:** https://github.com/FendtXerion3800/Fanatec-Pinout/wiki

### Arduino & ATmega328 References
- **Arduino Nano Datasheet:** https://www.arduino.cc/en/uploads/Main/ArduinoNanoManual23.pdf
- **ATmega328P Datasheet:** https://ww1.microchip.com/downloads/en/DeviceDoc/Atmel-7810-automotive-microcontrollers-atmega328p_datasheet.pdf
- **Arduino GPIO:** 40mA per pin, 200mA total per port
- **ADC:** 10-bit, 0-5V reference, ~13µs per conversion

---

## 13. CONCLUSION

This project is **technically feasible** with on-hand components and has clear development phases. The main challenge is device-specific HID parsing, which requires reverse-engineering your specific USB peripherals. Once that's understood, implementation is straightforward.

**Critical Success Factors:**
1. Correctly identify USB HID report structure (non-negotiable first step)
2. Precise GPIO timing for shifter pulses
3. Clean analog signal path for handbrake
4. Thorough testing before console deployment

**Estimated Total Time:** 3-4 weeks from hardware bringup to production-ready system

**Risk Level:** LOW (simple I/O conversion, no exotic protocols)

---

*Document prepared: June 2026*  
*Revision: 1.0 (Initial Scope)*
