/*
 * FANATEC USB ADAPTER - MAIN FIRMWARE (Phase 2: HID -> Fanatec mapping)
 *
 * Bridges two USB HID devices to a Fanatec wheel base's RJ12 ports:
 *   - Conspit H3 Hydraulic Handbrake -> analog brake output (PWM + RC filter)
 *   - Sim-Lab Push-Pull Shifter      -> sequential shift up/down GPIO pulses
 *
 * Hardware: Arduino Nano (ATmega328P) + MAX3421E USB Host module.
 * Both input devices connect simultaneously through a self-powered USB 2.0 hub
 * (see Pinout_Quick_Reference.txt "Multi-device power note").
 *
 * The VID/PID, report layouts, and value ranges below come from the device
 * discovery capture documented in src/discovery/Device_Discovery_Results.md.
 * The raw report bytes are delivered by the same HIDUniversal::ParseHIDData()
 * path used by the enumeration sketch, so the byte offsets here match exactly
 * what that sketch printed (report ID lands at buf[0]).
 *
 * Handbrake output target voltages (1.4V rest / 4.15V full pull) and the
 * 10kOhm+100nF RC filter values are measured/derived against genuine Fanatec
 * hardware -- see docs/analysis/FanaConnect_Verified_Findings.md. Priority
 * order for that output is repeatability > monotonicity > linearity > exact
 * voltage match, per Section 4.1 of that document.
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
// OUTPUT PIN ASSIGNMENT  (see Pinout_Quick_Reference.txt)
// ============================================================================
//
// Shifter pins idle as INPUT so the wheel base's internal pull-ups hold them
// HIGH (inactive); a shift drives the pin LOW briefly then releases it back to
// INPUT. We never drive a Fanatec input HIGH.
#define PIN_SHIFT_UP      A3          // -> shifter RJ12 pin 5 (UP)
#define PIN_SHIFT_DOWN    A5          // -> shifter RJ12 pin 4 (DOWN)
#define PIN_SHIFT_SEL     A1          // -> shifter RJ12 pin 3 (SEL): left as
                                      //    INPUT; base pull-up = HIGH = sequential
//
// Handbrake analog output: PWM on D3 (Timer2/OC2B) through an RC low-pass
// (R=10k, C=100nF) to the handbrake RJ12 pin 5 (AOUT). This filter was
// derived from the 62.5kHz PWM carrier and cross-checked against the
// genuine handbrake's own measured noise floor (~8.6mVpp) -- see
// docs/analysis/FanaConnect_Verified_Findings.md Sections 2.7 and 4.2.
// No impedance-matching/buffer op-amp is used. Instead, the Fanatec AOUT
// input impedance was directly measured at ~54kOhm (Verified Findings
// Section 4.2.1) -- comparable to the 10k filter resistor, so the divider it
// forms with the base's input is compensated in firmware below rather than
// in hardware. DUTY_MIN/DUTY_MAX target the *unloaded* filter output, not
// the delivered voltage, so that after the ~84.4% attenuation
// (54k/(10k+54k)) the base actually sees ~1.4V-4.15V. If a future revision
// adds a unity-gain buffer (MCP6002 recommended -- rail-to-rail on a bare
// 5V single supply, unlike the TL082 on hand), these constants should
// revert to the uncompensated 71/212 values.
#define PIN_HANDBRAKE_PWM 3
#define HB_DUTY_MIN       85          // ~1.66V unloaded -> ~1.4V delivered (compensated)
#define HB_DUTY_MAX       251         // ~4.92V unloaded -> ~4.15V delivered (compensated;
                                      //   leaves very little headroom below the 255 ceiling,
                                      //   see Verified Findings Section 4.2.1 caution)

// ============================================================================
// SHIFTER TIMING
// ============================================================================
#define SHIFT_PULSE_MS    50          // 40-100ms detectable; 50ms recommended
#define SHIFT_DEBOUNCE_MS 100         // min gap before the next shift

// ============================================================================
// SHARED STATE  (written in USB task context, read in loop; single-threaded)
// ============================================================================

struct {
  volatile bool     connected;
  volatile bool     up;              // shift-up requested (button held)
  volatile bool     down;            // shift-down requested (button held)
  uint32_t          lastShift;
  uint8_t           state;           // see SH_* state enum
  uint32_t          pulseStart;
} shifter;

struct {
  volatile bool     connected;
  volatile uint16_t raw;             // 0..HB_RAW_MAX
  uint8_t           lastDuty;
  uint32_t          lastUpdate;
} handbrake;

enum { SH_IDLE = 0, SH_PULSING_UP, SH_PULSING_DOWN, SH_DEBOUNCE };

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
    shifter.up   = (b & SH_UP_MASK)   != 0;
    shifter.down = (b & SH_DOWN_MASK) != 0;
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

  // Shifter pins float HIGH (inactive) via the base's pull-ups until pulsed.
  pinMode(PIN_SHIFT_UP, INPUT);
  pinMode(PIN_SHIFT_DOWN, INPUT);
  pinMode(PIN_SHIFT_SEL, INPUT);      // HIGH = sequential mode (base pull-up)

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
    if (!sh) { shifter.up = false; shifter.down = false; }
    Serial.println(sh ? F("Shifter connected") : F("Shifter disconnected"));
  }
}

// Non-blocking sequential-shift state machine: pulse the requested pin LOW for
// SHIFT_PULSE_MS, release to INPUT, then hold a debounce gap before the next.
void updateShifter() {
  uint32_t now = millis();

  switch (shifter.state) {
    case SH_IDLE:
      if (!shifter.connected) break;
      if (now - shifter.lastShift <= SHIFT_DEBOUNCE_MS) break;
      if (shifter.up) {
        digitalWrite(PIN_SHIFT_UP, LOW);
        pinMode(PIN_SHIFT_UP, OUTPUT);
        shifter.state = SH_PULSING_UP;
        shifter.pulseStart = now;
        shifter.lastShift = now;
        Serial.println(F("SHIFT UP"));
      } else if (shifter.down) {
        digitalWrite(PIN_SHIFT_DOWN, LOW);
        pinMode(PIN_SHIFT_DOWN, OUTPUT);
        shifter.state = SH_PULSING_DOWN;
        shifter.pulseStart = now;
        shifter.lastShift = now;
        Serial.println(F("SHIFT DOWN"));
      }
      break;

    case SH_PULSING_UP:
      if (now - shifter.pulseStart >= SHIFT_PULSE_MS) {
        pinMode(PIN_SHIFT_UP, INPUT);         // release -> floats HIGH
        shifter.state = SH_DEBOUNCE;
      }
      break;

    case SH_PULSING_DOWN:
      if (now - shifter.pulseStart >= SHIFT_PULSE_MS) {
        pinMode(PIN_SHIFT_DOWN, INPUT);
        shifter.state = SH_DEBOUNCE;
      }
      break;

    case SH_DEBOUNCE:
      if (now - shifter.pulseStart >= SHIFT_PULSE_MS + SHIFT_DEBOUNCE_MS) {
        shifter.state = SH_IDLE;
      }
      break;
  }
}

// Map the 12-bit brake axis to the verified 1.4-4.15V DELIVERED band (duty
// targets are pre-compensated for the ~54kOhm Fanatec input loading the
// filter, see HB_DUTY_MIN/MAX above) and drive the PWM.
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
