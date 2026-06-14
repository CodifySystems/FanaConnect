# Fanatec USB Adapter - Technical Implementation Guide

**Target Audience:** Expert Embedded Systems Engineer  
**Microcontroller:** Arduino Nano (ATmega328P)  
**USB Host:** felis/USB_Host_Shield_2.0  
**Input Devices:** Standard USB HID Game Controller (Handbrake, Shifter)

---

## 1. PROBLEM STATEMENT & TECHNICAL APPROACH

### Challenge
Game titles require direct peripheral connectivity for input recognition. Fanatec peripherals interface via RJ12 connectors on the wheel base, but external USB devices bypass this architecture. Solution bridges USB HID → Fanatec RJ12 protocol translation without firmware modification.

### Data Flow Architecture
```
┌─────────────────────────────────────────────────────────────────┐
│                        HOST USB BUS                             │
│  ┌──────────────────┐        ┌──────────────────┐              │
│  │ USB Handbrake    │        │ USB Shifter      │              │
│  │ (X-Axis: 0-Nbit) │        │ (Button1, Button2)│              │
│  └────────┬─────────┘        └────────┬─────────┘              │
│           │                           │                        │
│           └──────────────┬────────────┘                        │
│                          │                                     │
│                    [USB Host Shield]                           │
│                    (MAX3421E + SPI)                            │
└─────────────────────────────────────────────────────────────────┘
                              │ SPI (D10-D13)
                    ┌─────────▼──────────┐
                    │   Arduino Nano     │
                    │   (ATmega328P)     │
                    │                    │
                    │ ┌────────────────┐ │
                    │ │ Shifter Driver │─┼───→ RJ12 (Pin 4 & 5)
                    │ │ (A3, A5 GPIO)  │ │
                    │ └────────────────┘ │
                    │                    │
                    │ ┌────────────────┐ │
                    │ │Handbrake Driver│─┼───→ RJ12 (Pin 5)
                    │ │ (A0 PWM/ADC)   │ │
                    │ └────────────────┘ │
                    │                    │
                    └────────────────────┘
                              │
                    ┌─────────▼──────────────┐
                    │   Fanatec Wheel Base   │
                    │   (DD1/DD2/CSL DD)     │
                    └────────────────────────┘
```

### Protocol Translation Rules

| Direction | Source | Target | Mapping | Notes |
|-----------|--------|--------|---------|-------|
| Shifter (Up) | USB Button 1 | RJ12 Pin 5 | Button → GPIO LOW pulse (40-100ms) | Active LOW |
| Shifter (Down) | USB Button 2 | RJ12 Pin 4 | Button → GPIO LOW pulse (40-100ms) | Active LOW |
| Handbrake | USB X-Axis (0-Nbit) | RJ12 Pin 5 | Linear map to 0.4-5.0V | Analog signal |

---

## 2. USB HOST SHIELD INTEGRATION

### SPI Communication Layer
```cpp
// Hardware SPI allocation (fixed, non-negotiable for Nano)
// D10: SS   (Port B2) - ATmega328 SS tied to shield select
// D11: MOSI (Port B3) - Data to MAX3421E
// D12: MISO (Port B4) - Data from MAX3421E
// D13: SCK  (Port B5) - Serial clock
// D9:  INT  (Port B1) - Interrupt from MAX3421E
```

### Library Initialization Strategy

The felis USB_Host_Shield_2.0 library provides three key abstractions:

1. **USB** class: Core host controller managing enumeration, power, bandwidth
2. **HIDUniversal** class: Generic HID interface supporting boot and report protocols
3. **Device descriptor parsing**: Automatic VID/PID/descriptor matching

**Critical initialization sequence:**

```cpp
USB Usb;
HIDUniversal HID(&Usb);

void setup() {
  Serial.begin(115200);
  
  // Initialize USB host
  if (Usb.Init() == -1) {
    Serial.println("USB Host Shield failed to initialize");
    while(1) delay(1000);
  }
  
  // Attach HID universal parser
  HID.SetReportParser(0, this);  // Subclass HID to implement HIDReportParser
  
  Serial.println("USB Host initialized successfully");
}
```

**Key consideration:** The MAX3421E on the shield handles all USB protocol negotiation. The Arduino only needs to:
- Initialize SPI
- Poll `Usb.Task()` regularly (≥10ms polling interval)
- Parse HID reports from connected devices

### Device Enumeration

Upon device connection:

```cpp
void HIDReportParser::Parse(HID* hid, bool is_rpt_id, uint8_t len, uint8_t* buf) {
  // buf[] contains the raw HID report
  // is_rpt_id indicates if report ID is present at buf[0]
  // len = report length in bytes
  
  // Your parsing logic here
}
```

Standard USB HID Game Controller reports typically:
- Report ID (optional, often omitted for single-device endpoints)
- Button byte(s) (bit field for button states)
- Axis values (8-bit or 16-bit, signed or unsigned)

---

## 3. HID DEVICE DISCOVERY & CHARACTERIZATION

### Phase 1: Enumerate and Inspect Devices

**Objective:** Determine exact VID/PID and HID report structure for your USB peripherals.

```cpp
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
    Serial.print("Device found: VID=0x");
    Serial.print(HID.VID, HEX);
    Serial.print(" PID=0x");
    Serial.println(HID.PID, HEX);
    
    // Attempt to read HID report
    uint8_t report[64];
    uint16_t len = 0;
    
    // Try boot protocol first (standard gamepad)
    if (HID.GetReport(0, HID_REPORT_TYPE_INPUT, 0, 0, report, &len) == 0) {
      Serial.print("Report length: ");
      Serial.println(len);
      
      Serial.print("Raw bytes: ");
      for (uint16_t i = 0; i < len; i++) {
        Serial.print(report[i], HEX);
        Serial.print(" ");
      }
      Serial.println();
    }
    
    delay(500);  // Avoid spam
  }
}
```

**Expected outputs:**

For handbrake (typical HID joystick reporting X-axis):
```
Device found: VID=0xXXXX PID=0xXXXX
Report length: 8 (or 6, depending on descriptor)
Raw bytes: 00 78 00 00 00 00 00 00
           ^^ X-axis value (e.g., 0x78 = 120 decimal)
```

For shifter (typical HID joystick reporting buttons):
```
Device found: VID=0xXXXX PID=0xXXXX
Report length: 8
Raw bytes: 00 80 80 00 00 00 03 00
                                ^^ Button byte (bit 0 = Button1, bit 1 = Button2)
```

### Phase 2: Characterize Analog Input Range

**Handbrake X-Axis Discovery:**

Run the enumeration sketch while:
1. Releasing handbrake completely (full counterclockwise)
2. Applying half pressure
3. Fully engaging (full clockwise)

Log the X-axis byte values. Typical patterns:

- **8-bit unsigned:** 0x00 (released) → 0xFF (engaged)
- **16-bit signed little-endian:** 0x0000 (released) → 0x7FFF (engaged), or inverted
- **Arbitrary range:** 0 → 32768 (as you mentioned)

**Calibration note:** The Fanatec wheelbase auto-calibrates when you pull the handbrake to maximum on startup. The firmware learns the 0V and 5V endpoints. Your mapping must ensure:
- Minimum voltage: 0.4V at rest (prevents recalibration loops)
- Maximum voltage: 5.0V at full engagement

---

## 4. FANATEC RJ12 PROTOCOL SPECIFICATION

### Shifter Port Electrical Contract

**RJ12 Pinout (6P6C, sequential mode):**
```
Pin 1: GND     (Ground reference)
Pin 2: NC      (Not connected)
Pin 3: SEL     (Pulled HIGH internally, HIGH = Sequential mode)
Pin 4: DWN     (Pulled HIGH internally, LOW = Shift Down detected)
Pin 5: UP      (Pulled HIGH internally, LOW = Shift Up detected)
Pin 6: +5V     (Optional supply)
```

**Electrical characteristics:**
- Pin 3, 4, 5 have internal pull-up resistors (~10-50kΩ typical)
- Input is digital (not debounced)
- Fanatec firmware debounces (~20ms empirically)
- Active LOW logic (GND = active, floating = inactive)

**GPIO driver requirements:**
```cpp
// For shifter control (Arduino Nano pins A3, A5):

// Mode 1: OUTPUT + INPUT switching (preferred, safest)
// 
// When shifter command received:
//   digitalWrite(SHIFTER_UP, LOW);      // Set to OUTPUT, drive LOW
//   delayMicroseconds(50000);           // 50ms pulse (adjust if needed)
//   pinMode(SHIFTER_UP, INPUT);         // Release to INPUT (floating)
//   // Fanatec pull-up brings pin to HIGH
//
// Mode 2: OUTPUT HIGH/LOW manipulation (not recommended)
//   Risk: Arduino HIGH output conflicts with Fanatec pull-up
//   If used, always end state with OUTPUT LOW or INPUT

// Mode 3: Open-drain simulation
//   digitalWrite(SHIFTER_UP, LOW);
//   pinMode(SHIFTER_UP, OUTPUT);
//   delay(50);
//   pinMode(SHIFTER_UP, INPUT);
```

**Timing constraints:**
- Pulse minimum: 40ms (shorter may not be detected)
- Pulse maximum: 100ms (longer may cause double-shift)
- **Recommended:** 50-75ms pulse width
- Debounce delay before next shift: 100ms minimum

**Shifter state machine:**
```
IDLE
  ↓
[USB Button 1 pressed]
  ↓ (Drive Pin 5 LOW for 50ms)
SHIFTING_UP
  ↓ (Release Pin 5 to INPUT)
RELEASING
  ↓ (Wait 100ms for debounce)
IDLE (ready for next shift)
```

### Handbrake Port Electrical Contract

**RJ12 Pinout:**
```
Pin 1: GND     (Ground reference)
Pin 2: GND     (Optional, required for some models; tie to Pin 1)
Pin 3: NC      (Not connected)
Pin 4: NC      (Not connected)
Pin 5: AOUT    (Analog output, 0V-5V, impedance ~1-10kΩ source expected)
Pin 6: +5V     (Supply for sensor/circuit, optional)
```

**Analog signal specification:**
- **Range:** 0.4V (fully released) → 5.0V (fully engaged)
- **Resolution:** ~8-bit effective (255 discrete levels)
- **Source impedance:** ≤1kΩ (Fanatec ADC expects low-impedance source)
- **Settling time:** <100µs per spec, but aim for <50µs
- **Calibration:** Automatic on startup; wheelbase prompts to pull brake fully

**Handbrake transfer function:**

```
USB Raw Value (0 → N)  →  [Mapping Function]  →  0.4V → 5.0V  →  RJ12 Pin 5
                                ↓
        mappedValue = 0.4 + (usbValue / maxValue) * 4.6
                where maxValue = N (your measured max, typically 32768)
```

**PWM-to-Analog conversion (if using PWM):**

If using PWM instead of DAC:
- PWM frequency: ≥15kHz (well above audio range, reduces filter requirements)
- Duty cycle: 8% (0.4V) → 100% (5.0V) at 5V rail
- RC filter: R=10kΩ, C=100nF (corner freq ~160Hz, attenuates PWM ripple to <50mV)

**Measurement circuit (recommended):**
```
                    ┌─────────────────────────────────┐
                    │      Arduino Nano               │
                    │                                 │
         Pin A0 ────┤A0 (ADC0)     (output driver)  │
                    │                A1 ┌─[1kΩ]─┐   │
                    │                    │         │  │
                    │                    GND       └──┼──→ RJ12 Pin 5
                    │                                 │  (via resistor)
                    │  PWM output:                    │
                    │  Timer1: OC1A/OC1B (D9, D10)   │
                    │  Timer0: OC0A/OC0B (D5, D6)    │
                    │  Timer2: OC2A/OC2B (D3, D11)   │
                    │                                 │
                    └─────────────────────────────────┘

Option A: Use OC1A (D9) for PWM (16-bit Timer1, preferred)
          PWM freq = 16MHz / 256 / (prescaler) = ~61kHz with prescaler=1
          
Option B: Direct ADC simulation via potentiometer circuit
          R-string divider + op-amp buffer
```

---

## 5. FIRMWARE ARCHITECTURE

### Core Data Structures

```cpp
// Device state
struct DeviceState {
  struct {
    uint8_t connected;
    uint8_t button1;      // 0 = released, 1 = pressed
    uint8_t button2;      // 0 = released, 1 = pressed
    uint32_t lastShift;   // millis() timestamp
  } shifter;
  
  struct {
    uint8_t connected;
    uint16_t rawValue;    // 0 → N (from USB)
    uint16_t maxValue;    // Calibration constant
    uint32_t lastUpdate;
  } handbrake;
} device;

// GPIO state (shifter buttons)
struct ShifterGPIO {
  uint8_t upPin;
  uint8_t downPin;
  uint8_t state;        // 0=idle, 1=shifting_up, 2=shifting_down
  uint32_t pulseStart;
  uint8_t debounceDelay;  // ms
} shifter_gpio;

// Handbrake output
struct HandbrakeOutput {
  uint8_t pwmPin;
  uint8_t lastDuty;      // 0-255 (pwm_value)
  uint32_t lastUpdate;
} handbrake_output;
```

### Control Flow - Main Loop

```cpp
void setup() {
  Serial.begin(115200);
  
  // USB Host Shield
  if (Usb.Init() == -1) {
    Serial.println("FATAL: USB initialization failed");
    while(1) delay(1000);
  }
  
  // GPIO configuration
  pinMode(shifter_gpio.upPin, INPUT);
  pinMode(shifter_gpio.downPin, INPUT);
  
  // PWM for handbrake
  pinMode(handbrake_output.pwmPin, OUTPUT);
  analogWrite(handbrake_output.pwmPin, 20);  // ~0.4V at startup
  
  device.handbrake.maxValue = 32768;  // Adjust based on your device
  
  Serial.println("Initialization complete");
}

void loop() {
  // Service USB host controller
  Usb.Task();
  
  // Update shifter state machine
  updateShifterStateMachine();
  
  // Update handbrake analog output
  updateHandbrakeOutput();
  
  // Watchdog/diagnostics (optional)
  checkConnectionHealth();
  
  delay(10);  // 100Hz main loop frequency
}
```

### Shifter Driver Implementation

```cpp
void updateShifterStateMachine(void) {
  uint32_t now = millis();
  
  switch (shifter_gpio.state) {
    case SHIFTER_IDLE:
      if (device.shifter.connected) {
        // Check for shift commands from USB
        if (device.shifter.button1 && (now - device.shifter.lastShift > 150)) {
          // Shift up requested
          shifter_gpio.state = SHIFTER_SHIFTING_UP;
          shifter_gpio.pulseStart = now;
          
          // Drive pin LOW
          digitalWrite(shifter_gpio.upPin, LOW);
          pinMode(shifter_gpio.upPin, OUTPUT);
          
          device.shifter.lastShift = now;
          Serial.println("SHIFT: UP");
        }
        else if (device.shifter.button2 && (now - device.shifter.lastShift > 150)) {
          // Shift down requested
          shifter_gpio.state = SHIFTER_SHIFTING_DOWN;
          shifter_gpio.pulseStart = now;
          
          digitalWrite(shifter_gpio.downPin, LOW);
          pinMode(shifter_gpio.downPin, OUTPUT);
          
          device.shifter.lastShift = now;
          Serial.println("SHIFT: DOWN");
        }
      }
      break;
      
    case SHIFTER_SHIFTING_UP:
      if (now - shifter_gpio.pulseStart >= 50) {  // 50ms pulse
        // Release pin (INPUT lets it float HIGH)
        pinMode(shifter_gpio.upPin, INPUT);
        shifter_gpio.state = SHIFTER_DEBOUNCING_UP;
      }
      break;
      
    case SHIFTER_SHIFTING_DOWN:
      if (now - shifter_gpio.pulseStart >= 50) {
        pinMode(shifter_gpio.downPin, INPUT);
        shifter_gpio.state = SHIFTER_DEBOUNCING_DOWN;
      }
      break;
      
    case SHIFTER_DEBOUNCING_UP:
    case SHIFTER_DEBOUNCING_DOWN:
      if (now - shifter_gpio.pulseStart >= 150) {  // 100ms total debounce
        shifter_gpio.state = SHIFTER_IDLE;
      }
      break;
  }
}
```

### Handbrake Driver Implementation

```cpp
void updateHandbrakeOutput(void) {
  uint32_t now = millis();
  
  // Only update if value changed or 50ms elapsed
  if (device.handbrake.connected && 
      (now - device.handbrake.lastUpdate >= 50)) {
    
    // Map USB value (0 → maxValue) to PWM duty (20 → 255)
    // 20 = ~0.4V at 5V rail, 255 = 5.0V
    uint16_t pwmValue = map(device.handbrake.rawValue, 
                           0, device.handbrake.maxValue,
                           20, 255);
    
    // Clamp to safe range
    pwmValue = constrain(pwmValue, 20, 255);
    
    // Only write if value changed (reduce bus congestion)
    if (pwmValue != handbrake_output.lastDuty) {
      analogWrite(handbrake_output.pwmPin, pwmValue);
      handbrake_output.lastDuty = pwmValue;
      
      // Optional: Serial debug
      // Serial.print("Brake: ");
      // Serial.println(pwmValue);
    }
    
    device.handbrake.lastUpdate = now;
  }
  
  // Detect disconnection
  if (now - device.handbrake.lastUpdate > 500) {
    if (device.handbrake.connected) {
      device.handbrake.connected = 0;
      analogWrite(handbrake_output.pwmPin, 20);  // Safe state: minimum voltage
      Serial.println("Handbrake disconnected");
    }
  }
}
```

### HID Report Parser

```cpp
class GameControllerParser : public HIDReportParser {
public:
  virtual void Parse(HID* hid, bool isReport, uint8_t len, uint8_t* buf) {
    // Identify device by VID/PID
    uint16_t vid = hid->VID;
    uint16_t pid = hid->PID;
    
    // Handle multiple device types
    if (isHandbrakeDevice(vid, pid)) {
      parseHandbrake(buf, len);
    }
    else if (isShifterDevice(vid, pid)) {
      parseShifter(buf, len);
    }
  }
  
private:
  bool isHandbrakeDevice(uint16_t vid, uint16_t pid) {
    // Define your handbrake VID/PID here
    return (vid == 0x???? && pid == 0x????);
  }
  
  bool isShifterDevice(uint16_t vid, uint16_t pid) {
    // Define your shifter VID/PID here
    return (vid == 0x???? && pid == 0x????);
  }
  
  void parseHandbrake(uint8_t* buf, uint8_t len) {
    // Assuming standard HID game controller layout
    // Byte 1-2: X-Axis (little-endian 16-bit)
    if (len >= 2) {
      uint16_t rawValue = (buf[2] << 8) | buf[1];  // Adjust indices per your device
      device.handbrake.rawValue = rawValue;
      device.handbrake.connected = 1;
      device.handbrake.lastUpdate = millis();
    }
  }
  
  void parseShifter(uint8_t* buf, uint8_t len) {
    // Assuming standard HID game controller layout
    // Button byte typically at buf[5] or buf[6]
    if (len >= 6) {
      uint8_t buttonByte = buf[5];  // Adjust per your device
      
      device.shifter.button1 = (buttonByte >> 0) & 1;  // Button 0
      device.shifter.button2 = (buttonByte >> 1) & 1;  // Button 1
      
      device.shifter.connected = 1;
      
      // Debug output
      Serial.print("Shifter: ");
      Serial.print("B1="); Serial.print(device.shifter.button1);
      Serial.print(" B2="); Serial.println(device.shifter.button2);
    }
  }
} gameControllerParser;
```

### Instantiation and Attachment

```cpp
GameControllerParser gcParser;

void setup() {
  // ... USB initialization ...
  
  HID.SetReportParser(0, &gcParser);
}
```

---

## 6. POWER DELIVERY ARCHITECTURE

### Option A: USB Micro Supply (Recommended for Development)

```
[5V/1A USB Adapter] ──→ Arduino Micro USB
                        ├─ Regulator LDO (onboard)
                        ├─ +5V → USB Host Shield (draws ~150mA max)
                        ├─ +5V → GPIO drive for shifter pins (draws <5mA)
                        └─ PWM output → RC filter → Handbrake (draws <1mA)

Total draw: ~160mA typical, comfortable within USB 500mA spec
```

### Option B: Fanatec Base Supply (Long-term, Elegant)

The Fanatec wheel base provides regulated +5V on RJ12 Pin 6 (handbrake and shifter connectors).

**Current availability per port:**
- Handbrake port: ~200mA (verified by manufacturer)
- Shifter 1 & 2: ~100mA each (non-simultaneous operation)

**Implementation:**
```cpp
// Soft-start to prevent inrush current
// Fanatec supply can source current to external regulator

[Fanatec +5V] ──[Diode]──→ [Soft-start circuit] ──→ Arduino +5V

Soft-start design:
  - 100Ω resistor in series with supply
  - 1000µF capacitor on Nano +5V
  - 200Ω load resistor across cap (bleeds charge on disconnect)

This limits inrush to 50mA max and allows graceful powerup
```

**Pros:** Single cable from Fanatec base, no external PSU, elegant integration  
**Cons:** Supply dependent on Fanatec availability, potential brown-out if other devices draw

**Recommendation:** Start with Option A (USB), validate 1-hour runtime, then transition to Option B if stable.

---

## 7. HARDWARE ASSEMBLY SPECIFICATION

### Arduino Nano + USB Host Shield Stack

```cpp
/*
Pin allocation (Arduino Nano ATmega328P):

             ┌────────────────┐
     GND ────┤1      28 [D13]──┤──→ [USB Shield SCK]
    +5V  ────┤2      27 [D12]──┤──→ [USB Shield MISO]
   RST/PC6 ──┤3      26 [D11]──┤──→ [USB Shield MOSI]
    GND  ────┤4      25 [D10]──┤──→ [USB Shield SS]
   RXD  ────┤5      24 [D9]───┤──→ [USB Shield INT]
   TXD  ────┤6      23 [D8]───┤──→ 
    NC   ────┤7      22 [D7]───┤──→ 
    NC   ────┤8      21 [D6]───┤──→ [Handbrake PWM]
   Vref  ────┤9      20 [D5]───┤──→ 
    GND  ────┤10     19 [D4]───┤──→ 
   +5V   ────┤11     18 [D3]───┤──→ 
    NC   ────┤12     17 [D2]───┤──→ 
   GND   ────┤13     16 [D1]───┤──→ [Serial TX]
   +5V   ────┤14     15 [D0]───┤──→ [Serial RX]
             │                 │
    USB  ────┤ A0             A1├──→ [Shifter SEL]
    Host ────┤ A2             A3├──→ [Shifter UP]
    Shield   │ A4             A5├──→ [Shifter DOWN]
             └────────────────┘

Nano side: Stack USB Shield on top (SPI passthrough)
           Connect GPIO/PWM via pin header or solder
*/
```

### RJ12 Connector Wiring

**Shifter Port (to Fanatec Base):**
```
RJ12 Pin 1 (GND)   ──→ Arduino GND [via 1kΩ resistor, optional]
RJ12 Pin 3 (SEL)   ──→ Not used (leave floating for sequential mode)
RJ12 Pin 4 (DWN)   ──→ Arduino A5 [via 1kΩ resistor]
RJ12 Pin 5 (UP)    ──→ Arduino A3 [via 1kΩ resistor]
RJ12 Pin 6 (+5V)   ──→ [Future: tie to Arduino +5V for power source]
```

**Handbrake Port (to Fanatec Base):**
```
RJ12 Pin 1 (GND)   ──→ Arduino GND
RJ12 Pin 2 (GND)   ──→ Arduino GND [Clubsport USB adapter, optional]
RJ12 Pin 5 (AOUT)  ──→ [RC Filter] ──→ Fanatec expects 1kΩ source impedance max
RJ12 Pin 6 (+5V)   ──→ [Future: tie to Arduino +5V supply rail]

RC Filter (recommended):
  Arduino PWM (D6) ──[10kΩ]──┬──→ RJ12 Pin 5
                               │
                             [100nF]
                               │
                              GND
```

---

## 8. DEVELOPMENT & TESTING PROTOCOL

### Phase 1: USB Enumeration (2-4 hours)

**Goal:** Obtain VID/PID and HID report structure for both devices

1. Load enumeration sketch
2. Connect handbrake USB only → log outputs
3. Connect shifter USB only → log outputs
4. Document:
   - Exact VID/PID for each
   - Report length
   - Byte positions of X-axis and buttons
   - Value ranges (min/max for axis)

**Success criteria:**
- Serial monitor shows VID/PID clearly
- Raw HID reports printed and changing as device actuated
- Identify which byte(s) contain relevant data

### Phase 2: GPIO Driver Validation (4-6 hours)

**Goal:** Verify shifter GPIO logic works at Nano speed

1. Implement shifter state machine
2. Test with logic analyzer or scope:
   - Pin A3 & A5 GPIO transitions
   - Pulse width (should be 50ms)
   - Release timing (INPUT mode)
3. Verify electrical safety (no >5.5V, <40mA per pin)

**Test sequence:**
```cpp
// Simple test without USB
digitalWrite(A3, LOW);
pinMode(A3, OUTPUT);
delay(50);
pinMode(A3, INPUT);
delay(100);
```

**Measurement:** Oscilloscope on pin should show LOW pulse ~50ms, then return to HIGH

### Phase 3: Handbrake PWM Calibration (4-6 hours)

**Goal:** Establish correct USB value → PWM duty mapping

1. Connect multimeter (DC voltage) to RJ12 Pin 5 handbrake output
2. Apply known USB input values (0%, 25%, 50%, 75%, 100%)
3. Measure corresponding output voltage
4. Create calibration table

**Expected result:**
```
USB 0%     → 0.4V
USB 25%    → 1.55V  (0.4 + 4.6*0.25)
USB 50%    → 2.7V
USB 75%    → 3.85V
USB 100%   → 5.0V
```

**Adjustment:** If mapping is non-linear, apply gain/offset correction in firmware.

### Phase 4: Integration & Game Testing (8-12 hours)

1. Connect both USB devices
2. Run full firmware on Nano
3. Plug RJ12 cables into Fanatec base
4. Boot Fanatec wheel base → should auto-calibrate handbrake (prompt to pull brake fully)
5. Check Fanatec settings → verify shifter and handbrake appear as input devices
6. Launch game (Assetto Corsa, iRacing, etc.)
7. Test functionality:
   - Shift up: left paddle on USB shifter
   - Shift down: right paddle on USB shifter
   - Handbrake: apply full pressure, measure response
8. Measure latency with oscilloscope (USB event → GPIO/analog change)

**Acceptance criteria:**
- Shifter latency: <50ms (USB poll ~10ms + processing ~10ms + GPIO transition ~1ms)
- Handbrake latency: <30ms (USB poll ~10ms + PWM update ~1ms)
- No missed shifts or phantom inputs over 1-hour session

---

## 9. DIAGNOSTIC & DEBUG FEATURES

### Serial Debug Output Format

```cpp
void printDebugInfo(void) {
  uint32_t now = millis();
  static uint32_t lastPrint = 0;
  
  if (now - lastPrint >= 500) {  // Every 500ms
    Serial.print("T=");
    Serial.print(now);
    
    Serial.print(" | Shifter: ");
    Serial.print(device.shifter.connected ? "OK" : "NC");
    Serial.print(" B1=");
    Serial.print(device.shifter.button1);
    Serial.print(" B2=");
    Serial.print(device.shifter.button2);
    
    Serial.print(" | Brake: ");
    Serial.print(device.handbrake.connected ? "OK" : "NC");
    Serial.print(" Val=");
    Serial.print(device.handbrake.rawValue);
    Serial.print("/");
    Serial.print(device.handbrake.maxValue);
    Serial.print(" PWM=");
    Serial.print(handbrake_output.lastDuty);
    
    Serial.print(" | Temp=");
    Serial.print(readInternalTemp());
    Serial.println("C");
    
    lastPrint = now;
  }
}
```

### Health Check / Watchdog

```cpp
void checkConnectionHealth(void) {
  uint32_t now = millis();
  static uint32_t lastHealth = 0;
  
  if (now - lastHealth >= 5000) {  // Every 5 seconds
    
    // Check for USB staleness
    if (Usb.getUsbTaskState() != USB_STATE_RUNNING) {
      Serial.println("ERROR: USB not running");
    }
    
    // Check for device disconnections
    if (device.shifter.connected && (now - device.shifter.lastShift > 10000)) {
      Serial.println("WARNING: No shifter activity for 10s");
    }
    
    if (device.handbrake.connected && (now - device.handbrake.lastUpdate > 500)) {
      Serial.println("WARNING: Handbrake stale");
    }
    
    lastHealth = now;
  }
}
```

### Internal Temperature Monitoring

The ATmega328P has an internal temperature sensor. Useful for detecting thermal stress:

```cpp
int readInternalTemp(void) {
  // Reference: https://arduino.stackexchange.com/questions/409/
  ADMUX = (1 << REFS1) | (1 << REFS0) | (1 << MUX3);
  delay(2);
  ADCSRA |= (1 << ADSC);
  while (bit_is_set(ADCSRA, ADSC));
  
  uint16_t raw = ADCL;
  raw |= (ADCH << 8);
  
  // Conversion: (raw - 125) / 1.22 + 25 (approximate)
  return (raw - 125) * 82 / 100 + 25;
}
```

---

## 10. PRODUCTION CHECKLIST

- [ ] USB enumeration and HID parsing verified
- [ ] Shifter GPIO timing validated (scope/LA)
- [ ] Handbrake PWM-to-voltage mapping calibrated
- [ ] RJ12 connector assembly verified (continuity)
- [ ] Fanatec base firmware at latest version
- [ ] Full 1-hour gameplay session without errors
- [ ] Latency measurements <target thresholds
- [ ] Thermal profile <50°C continuous
- [ ] Power consumption measured (<250mA)
- [ ] Code comments and documentation complete
- [ ] Serial debug output disabled for production
- [ ] Watchdog timer enabled (optional, hardening)
- [ ] EEPROM calibration data saved (if needed)

---

## 11. BILL OF MATERIALS

| Component | Qty | Mfr | Cost | Notes |
|-----------|-----|-----|------|-------|
| Arduino Nano ATmega328P | 1 | Various | $6-10 | Requires FTDI serial chip |
| USB Host Shield 2.0 Mini | 1 | sparkfun/felis | $20-25 | Max3421E + SPI headers |
| RJ12 Female Connector (6P6C) | 2 | various | $1-2 | Telephone jack compatible |
| RJ12 Stranded Cable (6-wire) | 3m | various | $2-3 | For jumpers |
| Resistor 1kΩ 1/4W | 6 | any | $0.10 | GPIO current limiting |
| Resistor 10kΩ 1/4W | 1 | any | $0.05 | RC filter |
| Capacitor 100nF (0.1µF) | 1 | any | $0.10 | RC filter high-freq |
| Capacitor 1000µF 6.3V | 1 | any | $0.20 | Power supply decoupling |
| USB Micro-B Cable | 1 | any | $2-3 | For Arduino power |
| USB 5V/1A Power Adapter | 1 | any | $5-8 | Option A supply |
| Perfboard 5x7cm | 1 | any | $1-2 | Component mounting |
| Hookup Wire 22AWG | 10m | any | $2-3 | Soldering |
| **Total** | | | **$40-60** | Excludes USB devices |

---

## 12. REFERENCES

- **USB Host Shield 2.0:** https://github.com/felis/USB_Host_Shield_2.0
  - `/examples/HID/hidboot` - Boot protocol parser
  - `/examples/HID/HIDBoot` - Advanced HID enumeration

- **Fanatec Pinouts:** https://github.com/FendtXerion3800/Fanatec-Pinout/wiki
  - Shifter spec: RJ12 Pin 1,3,4,5,6; active LOW; sequential default
  - Handbrake spec: RJ12 Pin 1,2,5,6; analog 0-5V; auto-calibrating

- **ATmega328P Datasheet:** Microchip DS40001974
  - GPIO characteristics (source/sink current)
  - PWM timer options and frequencies
  - ADC internal reference and temperature sensor

- **SPI Protocol:** Microchip SPI Physical Layer Spec
  - MAX3421E SPI interface timing

---

## 13. KNOWN ISSUES & WORKAROUNDS

### Issue 1: Max3421E SPI Timing Sensitive
**Symptom:** USB enumeration fails, "USB Init failed" message  
**Root cause:** SPI clock skew on breadboard, loose connections  
**Workaround:**
- Solder headers directly or use quality jumpers <5cm
- Add 100µF capacitor very close to MAX3421E power pins
- Verify all ground connections with multimeter

### Issue 2: Handbrake Calibration Keeps Resetting
**Symptom:** Fanatec repeatedly prompts to calibrate handbrake  
**Root cause:** Minimum voltage dips below 0.4V  
**Workaround:**
- Ensure PWM duty cycle at rest is ≥20/255 (~0.39V)
- Increase minimum value in code: `constrain(pwmValue, 25, 255)`
- Add bias resistor: connect 10kΩ from +5V to RJ12 Pin 5 (increases minimum voltage)

### Issue 3: Shifter Pulses Detected as Double-Shifts
**Symptom:** Each shift command registers as two shifts  
**Root cause:** Pin bounce or pulse too long  
**Workaround:**
- Reduce pulse width to 40ms and increase debounce to 150ms
- Add 100nF capacitor to shifter pins (at Fanatec end)
- Verify GPIO pin is fully releasing to INPUT (not stuck LOW)

### Issue 4: USB Device Not Recognized During Enumeration
**Symptom:** VID/PID not appearing in serial output  
**Root cause:** Device not supported by HIDUniversal, or driver conflicts on PC  
**Workaround:**
- Verify device works on PC/console without Nano first
- Try both HIDUniversal and HIDBootParser classes
- Check for spurious USB resets in serial monitor
- Add USB hub if using high-current devices

### Issue 5: Intermittent Connection Loss (USB dropouts)
**Symptom:** Shifter/handbrake stop responding for 500ms+  
**Root cause:** Power brownout, EMI on SPI lines, insufficient debounce time  
**Workaround:**
- Add larger input capacitor (1000µF) to Nano +5V rail
- Route SPI lines away from PWM output, shifter GPIO
- Twist shield and ground wires together
- Increase `Usb.Task()` polling rate to 5ms (in loop `delay(5)`)
- Add ferrite beads to USB power input

---

**Document Version:** 2.0 (Expert Level)  
**Last Updated:** June 2026  
**Scope:** Complete technical implementation for experienced embedded systems engineer
