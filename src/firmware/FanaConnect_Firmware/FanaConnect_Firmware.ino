/*
 * FANATEC USB ADAPTER - MAIN FIRMWARE (Phase 2: HID -> Fanatec mapping)
 *
 * Bridges two USB HID devices to a Fanatec wheel base's RJ12 ports:
 *   - Conspit H3 Hydraulic Handbrake -> analog brake output (PWM + RC filter)
 *   - Sim-Lab Push-Pull Shifter      -> sequential shift up/down GPIO pulses
 *
 * Hardware: ATmega328P (16MHz, 5V) + MAX3421E USB host. Two builds are
 * supported, selected with FANACONNECT_BOARD below:
 *   BOARD_PROTOTYPE  - Arduino Nano + "UHS mini" MAX3421E module (Rev A,
 *                      docs/Build_Guide.md)
 *   BOARD_PCB_REV_B  - integrated custom PCB (docs/pcb/FanaConnect_PCB_Spec.md)
 * Both input devices connect at the same time through a USB hub (external
 * self-powered hub on the prototype, onboard hub on the PCB).
 *
 * The VID/PID, report layouts, and value ranges below come from the device
 * discovery capture documented in src/discovery/Device_Discovery_Results.md.
 * The raw report bytes are delivered by the same HIDUniversal::ParseHIDData()
 * path used by the enumeration sketch, so the byte offsets here match exactly
 * what that sketch printed (report ID lands at buf[0]).
 *
 * Handbrake output target voltages (1.4V rest / 4.15V full pull), the
 * 10kOhm+100nF RC filter and the ~54kOhm base input impedance are
 * measured/derived against genuine Fanatec hardware -- see
 * docs/analysis/FanaConnect_Verified_Findings.md. Priority order for that
 * output is repeatability > monotonicity > linearity > exact voltage match
 * (Section 4.1 of that document). Circuit: docs/Design.md.
 *
 * Serial: 115200 baud (diagnostics).
 */

#include <Usb.h>
#include <usbhub.h>
#include <hiduniversal.h>

// ============================================================================
// DISCOVERED DEVICE PROFILES  (see Device_Discovery_Results.md)
// ============================================================================

// -- Conspit H3 Hydraulic Handbrake --------------------------------------
// 64-byte report; brake pressure = 12-bit little-endian axis in bytes [1:2].
#define HANDBRAKE_VID     0x3514
#define HANDBRAKE_PID     0x000A
#define HB_AXIS_LO_BYTE   1
#define HB_AXIS_HI_BYTE   2
#define HB_RAW_MAX        4095        // 0xFFF, fully engaged (rest = 0)

// -- Sim-Lab Push-Pull Shifter -------------------------------------------
// 1-byte report; buttons in byte [0]. Single lever -> up/down never co-occur.
#define SHIFTER_VID       0x04D8
#define SHIFTER_PID       0xE75F
#define SH_BUTTON_BYTE    0
#define SH_UP_MASK        0x01        // bit 0 = shift up
#define SH_DOWN_MASK      0x02        // bit 1 = shift down

// ============================================================================
// BOARD SELECTION
// ============================================================================
#define BOARD_PROTOTYPE   0           // Nano + UHS mini module (Rev A)
#define BOARD_PCB_REV_B   1           // integrated custom PCB (Rev B)
#ifndef FANACONNECT_BOARD
#define FANACONNECT_BOARD BOARD_PROTOTYPE
#endif

// ============================================================================
// OUTPUT PIN ASSIGNMENT  (see docs/Design.md)
// ============================================================================
//
// The base sees each shift line as a switch to GND with its own pull-up. We
// only ever pull a line LOW or let it go -- a Fanatec input is never driven
// HIGH.
//   Prototype: the GPIO itself does this (INPUT = released, OUTPUT LOW =
//              pressed) through a series resistor.
//   PCB Rev B: each line has an N-MOSFET to GND; the GPIO drives the gate
//              (HIGH = pressed), and gate pull-downs keep the lines released
//              while the MCU is in reset or unpowered.
#if FANACONNECT_BOARD == BOARD_PCB_REV_B
  #define PIN_SHIFT_UP    A3          // gate, FET -> shifter RJ12 pin 5 (UP)
  #define PIN_SHIFT_DOWN  A2          // gate, FET -> shifter RJ12 pin 4 (DOWN)
                                      //   (A4/A5 are the I2C bus on this board)
  #define PIN_HPAT_EN     A1          // HIGH = H-pattern (SEL low, pins 4/5 to
                                      //   DAC). Held LOW: sequential only.
  #define SHIFT_ACTIVE_HIGH_FET 1
  #define HB_BUFFERED     1           // op-amp buffer after the RC filter
#else
  #define PIN_SHIFT_UP    A3          // -> shifter RJ12 pin 5 (UP)
  #define PIN_SHIFT_DOWN  A5          // -> shifter RJ12 pin 4 (DOWN)
  #define PIN_SHIFT_SEL   A1          // -> shifter RJ12 pin 3 (SEL), unwired;
                                      //    INPUT, base pull-up = HIGH = sequential
  #define SHIFT_ACTIVE_HIGH_FET 0
  #ifndef HB_BUFFERED
  #define HB_BUFFERED     1           // 1 = MCP6002 buffer fitted (final Rev A
                                      //     circuit); 0 = bare RC filter
  #endif
#endif

// Handbrake analog output: PWM on D3 (Timer2/OC2B, 62.5kHz) through an RC
// low-pass (R=10k, C=100nF) to the handbrake RJ12 pin 5. The base's input was
// measured at ~54kOhm (Verified Findings 4.2.1), which loads a bare 10k filter
// to ~84.4%. With the unity-gain buffer fitted that loading disappears; without
// it the duty is scaled up to compensate.
//
// The PWM high level IS the 5V rail, so the output is ratiometric to it.
// Measure your rail under load and set VCC_MV, otherwise every voltage below is
// off by the same ratio. (A Nano on USB power typically sits near 4.6-4.7V
// because of its series diode; unbuffered, that rail cannot reach 4.15V.)
#define PIN_HANDBRAKE_PWM 3
#ifndef VCC_MV
#define VCC_MV            5000UL      // measured 5V rail, millivolts
#endif
#define HB_REST_MV        1400UL      // delivered at rest      (verified target)
#define HB_FULL_MV        4150UL      // delivered at full pull (verified target)
#define HB_R_FILTER       10000UL     // RC filter series resistor, ohms
#define HB_Z_IN           54000UL     // measured Fanatec input impedance, ohms

#if HB_BUFFERED
  #define HB_FILTER_MV(mv) (mv)
#else
  #define HB_FILTER_MV(mv) ((mv) * (HB_R_FILTER + HB_Z_IN) / HB_Z_IN)
#endif
#define HB_DUTY_RAW(mv)   ((HB_FILTER_MV(mv) * 255UL + VCC_MV / 2) / VCC_MV)
#define HB_DUTY(mv)       (HB_DUTY_RAW(mv) > 255UL ? 255 : (uint8_t)HB_DUTY_RAW(mv))

// At VCC_MV = 5000: buffered 71 / 212, unbuffered 85 / 251.
const uint8_t HB_DUTY_MIN = HB_DUTY(HB_REST_MV);
const uint8_t HB_DUTY_MAX = HB_DUTY(HB_FULL_MV);

// ============================================================================
// SHIFTER TIMING
// ============================================================================
#define SHIFT_PULSE_MS    50          // minimum time a shift line is held LOW
#define SHIFT_GAP_MS      100         // minimum released time between shifts

// ============================================================================
// SHARED STATE  (written in USB task context, read in loop; single-threaded)
// ============================================================================

struct {
  volatile bool     connected;
  volatile bool     up;              // shift-up button currently held
  volatile bool     down;            // shift-down button currently held
  volatile bool     upLatch;         // a new shift-up press not yet output
  volatile bool     downLatch;       // a new shift-down press not yet output
  uint8_t           state;           // see SH_* state enum
  uint32_t          stamp;           // start of the current pulse / gap
} shifter;

struct {
  volatile bool     connected;
  volatile uint16_t raw;             // 0..HB_RAW_MAX
  uint8_t           lastDuty;
  uint32_t          lastUpdate;
} handbrake;

enum { SH_IDLE = 0, SH_ACTIVE_UP, SH_ACTIVE_DOWN, SH_GAP };

void shiftAssert(uint8_t pin);
void shiftRelease(uint8_t pin);

// ============================================================================
// HID PLUMBING
// ============================================================================
//
// Each connected device binds to its own HIDUniversal instance (order of
// enumeration is not guaranteed, so we route by VID/PID inside the callback,
// not by which instance fired). Two instances cover handbrake + shifter; the
// hub object is required for enumeration behind a USB hub.

class DeviceHID : public HIDUniversal {
public:
  DeviceHID(USB *p) : HIDUniversal(p) {}
  uint16_t vid() { return VID; }
  uint16_t pid() { return PID; }

protected:
  void ParseHIDData(USBHID *hid, bool is_rpt_id, uint8_t len, uint8_t *buf) override {
    if (VID == HANDBRAKE_VID && PID == HANDBRAKE_PID) {
      parseHandbrake(len, buf);
    } else if (VID == SHIFTER_VID && PID == SHIFTER_PID) {
      parseShifter(len, buf);
    }
  }

private:
  void parseHandbrake(uint8_t len, uint8_t *buf) {
    if (len <= HB_AXIS_HI_BYTE) return;                 // need bytes [1:2]
    handbrake.raw = (uint16_t)buf[HB_AXIS_LO_BYTE] |
                    ((uint16_t)buf[HB_AXIS_HI_BYTE] << 8);
  }

  void parseShifter(uint8_t len, uint8_t *buf) {
    if (len <= SH_BUTTON_BYTE) return;                  // need byte [0]
    uint8_t b = buf[SH_BUTTON_BYTE];
    bool up   = (b & SH_UP_MASK)   != 0;
    bool down = (b & SH_DOWN_MASK) != 0;
    // One press = one shift: latch only the released->pressed edge, so a
    // lever that is held does not repeat, and a quick tap is not lost.
    if (up   && !shifter.up)   shifter.upLatch   = true;
    if (down && !shifter.down) shifter.downLatch = true;
    shifter.up   = up;
    shifter.down = down;
  }
};

USB       Usb;
USBHub    Hub(&Usb);
DeviceHID Hid1(&Usb);
DeviceHID Hid2(&Usb);

// ============================================================================
// SETUP
// ============================================================================

void setup() {
  Serial.begin(115200);
  while (!Serial) { delay(10); }

  Serial.println(F("\nFanaConnect firmware - HID -> Fanatec bridge"));

  // Shift lines start released (base pull-ups hold them HIGH = inactive).
  shiftRelease(PIN_SHIFT_UP);
  shiftRelease(PIN_SHIFT_DOWN);
#if FANACONNECT_BOARD == BOARD_PCB_REV_B
  digitalWrite(PIN_HPAT_EN, LOW);     // sequential mode; H-pattern not implemented
  pinMode(PIN_HPAT_EN, OUTPUT);
#else
  pinMode(PIN_SHIFT_SEL, INPUT);      // HIGH = sequential mode (base pull-up)
#endif

  // Handbrake PWM: reconfigure Timer2 for ~62.5kHz fast PWM so the RC filter
  // (corner ~160Hz) yields a clean DC level with minimal ripple. This touches
  // only Timer2 (D3/D11) and leaves Timer0/millis() untouched. analogWrite(3,)
  // afterwards only sets OCR2B + COM2B1, preserving this mode/prescaler.
  pinMode(PIN_HANDBRAKE_PWM, OUTPUT);
  TCCR2A = _BV(COM2B1) | _BV(WGM21) | _BV(WGM20);       // non-inverting, fast PWM
  TCCR2B = _BV(CS20);                                    // prescaler = 1
  analogWrite(PIN_HANDBRAKE_PWM, HB_DUTY_MIN);           // rest voltage (~1.4V delivered)
  handbrake.lastDuty = HB_DUTY_MIN;

  shifter.state = SH_IDLE;

  if (Usb.Init() == -1) {
    Serial.println(F("FATAL: USB Host init failed"));
    while (1) { delay(1000); }
  }
  Serial.print(F("Handbrake duty rest/full: "));
  Serial.print(HB_DUTY_MIN); Serial.print('/'); Serial.println(HB_DUTY_MAX);
  Serial.println(F("USB Host ready. Waiting for devices..."));
}

// ============================================================================
// MAIN LOOP
// ============================================================================

void loop() {
  Usb.Task();

  updateConnectionState();
  updateShifter();
  updateHandbrake();
}

// Derive connection flags from live HID readiness so idle devices (the shifter
// sends reports only on change) are never falsely treated as disconnected.
void updateConnectionState() {
  bool hb = false, sh = false;
  DeviceHID *insts[2] = { &Hid1, &Hid2 };
  for (uint8_t i = 0; i < 2; i++) {
    if (!insts[i]->isReady()) continue;
    uint16_t v = insts[i]->vid(), p = insts[i]->pid();
    if (v == HANDBRAKE_VID && p == HANDBRAKE_PID) hb = true;
    else if (v == SHIFTER_VID && p == SHIFTER_PID) sh = true;
  }

  if (hb != handbrake.connected) {
    handbrake.connected = hb;
    Serial.println(hb ? F("Handbrake connected") : F("Handbrake disconnected"));
  }
  if (sh != shifter.connected) {
    shifter.connected = sh;
    if (!sh) {                        // drop held state so a line can't stick LOW
      shifter.up = shifter.down = false;
      shifter.upLatch = shifter.downLatch = false;
    }
    Serial.println(sh ? F("Shifter connected") : F("Shifter disconnected"));
  }
}

// Pull a shift line LOW ("switch closed") or let it go ("switch open").
void shiftAssert(uint8_t pin) {
#if SHIFT_ACTIVE_HIGH_FET
  digitalWrite(pin, HIGH);
  pinMode(pin, OUTPUT);
#else
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
#endif
}

void shiftRelease(uint8_t pin) {
#if SHIFT_ACTIVE_HIGH_FET
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
#else
  pinMode(pin, INPUT);                // floats; base pull-up returns it HIGH
#endif
}

// Non-blocking sequential-shift state machine. Each new press pulls its line
// LOW and keeps it LOW for as long as the lever is held (minimum
// SHIFT_PULSE_MS), the way the genuine shifter's switch does; then the line is
// released for at least SHIFT_GAP_MS before the next shift can start. A press
// that arrives during a pulse or gap stays latched and is output next.
void updateShifter() {
  uint32_t now = millis();

  switch (shifter.state) {
    case SH_IDLE:
      if (!shifter.connected) break;
      if (shifter.upLatch) {
        shifter.upLatch = false;
        shiftAssert(PIN_SHIFT_UP);
        shifter.state = SH_ACTIVE_UP;
        shifter.stamp = now;
        Serial.println(F("SHIFT UP"));
      } else if (shifter.downLatch) {
        shifter.downLatch = false;
        shiftAssert(PIN_SHIFT_DOWN);
        shifter.state = SH_ACTIVE_DOWN;
        shifter.stamp = now;
        Serial.println(F("SHIFT DOWN"));
      }
      break;

    case SH_ACTIVE_UP:
      if (now - shifter.stamp >= SHIFT_PULSE_MS && !shifter.up) {
        shiftRelease(PIN_SHIFT_UP);
        shifter.state = SH_GAP;
        shifter.stamp = now;
      }
      break;

    case SH_ACTIVE_DOWN:
      if (now - shifter.stamp >= SHIFT_PULSE_MS && !shifter.down) {
        shiftRelease(PIN_SHIFT_DOWN);
        shifter.state = SH_GAP;
        shifter.stamp = now;
      }
      break;

    case SH_GAP:
      if (now - shifter.stamp >= SHIFT_GAP_MS) {
        shifter.state = SH_IDLE;
      }
      break;
  }
}

// Map the 12-bit brake axis linearly onto HB_DUTY_MIN..HB_DUTY_MAX (the
// verified 1.4-4.15V delivered band, see the duty derivation above).
void updateHandbrake() {
  if (!handbrake.connected) {
    if (handbrake.lastDuty != HB_DUTY_MIN) {
      analogWrite(PIN_HANDBRAKE_PWM, HB_DUTY_MIN);       // safe rest voltage
      handbrake.lastDuty = HB_DUTY_MIN;
    }
    return;
  }

  uint16_t raw = handbrake.raw;
  if (raw > HB_RAW_MAX) raw = HB_RAW_MAX;
  uint8_t duty = (uint8_t)map(raw, 0, HB_RAW_MAX, HB_DUTY_MIN, HB_DUTY_MAX);

  if (duty != handbrake.lastDuty) {
    analogWrite(PIN_HANDBRAKE_PWM, duty);
    handbrake.lastDuty = duty;
  }
}
