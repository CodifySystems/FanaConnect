/*
 * FANATEC USB ADAPTER - USB DEVICE DISCOVERY & ENUMERATION SKETCH
 * 
 * Purpose: Discover and characterize USB HID Game Controller devices
 *          (Handbrake and Sequential Shifter)
 * 
 * Hardware: Arduino Nano (ATmega328P) + USB Host Shield 2.0
 * 
 * This sketch:
 * 1. Initializes USB Host Shield (SPI interface to MAX3421E)
 * 2. Detects when USB HID devices are connected
 * 3. Reads raw HID reports from connected devices
 * 4. Displays VID/PID and raw report data via serial
 * 5. Allows identification of report structure (bytes, button positions, axis ranges)
 * 
 * Serial Output: 115200 baud
 * 
 * USAGE:
 * 1. Load this sketch onto Arduino Nano
 * 2. Connect USB Host Shield to Nano SPI pins (D10-D13, D9)
 * 3. Open Serial Monitor (Tools → Serial Monitor, 115200 baud)
 * 4. Connect handbrake USB device → note VID/PID and report data
 * 5. Connect shifter USB device → note VID/PID and report data
 * 6. Actuate devices (move brake lever, press shift buttons)
 * 7. Observe changes in raw report bytes to identify:
 *    - Which byte contains brake pressure (0-32768 range)
 *    - Which byte contains shift buttons (Button 1 / Button 2)
 * 8. Document findings for main firmware implementation
 * 
 * Expected Output Format:
 * ─────────────────────────────────────────────────────────
 * Device Connected: VID=0x####, PID=0x####
 * Report Length: ## bytes
 * Report Data (hex): XX XX XX XX XX XX XX XX
 * Report Data (dec): ### ### ### ### ### ### ### ###
 * ─────────────────────────────────────────────────────────
 * 
 */

#include <Usb.h>
#include <usbhub.h>
#include <hiduniversal.h>

// ============================================================================
// USB HOST SHIELD SETUP
// ============================================================================
//
// HIDUniversal keeps VID/PID as protected members and delivers raw report
// bytes only via the protected ParseHIDData() callback - there is no public
// GetReport()/VID/PID accessor on the base class. Subclassing it is the
// documented way (see examples/HID/USBHID_desc) to get at both.

class HIDUniversal2 : public HIDUniversal {
public:
  HIDUniversal2(USB *p) : HIDUniversal(p) {}

  uint16_t GetVID() { return VID; }
  uint16_t GetPID() { return PID; }

  volatile bool reportAvailable = false;
  uint8_t report[64];
  uint16_t reportLen = 0;

protected:
  void ParseHIDData(USBHID *hid, bool is_rpt_id, uint8_t len, uint8_t *buf) override {
    if (len > sizeof(report)) len = sizeof(report);
    memcpy(report, buf, len);
    reportLen = len;
    reportAvailable = true;
  }
};

USB Usb;
USBHub Hub1(&Usb);           // USB hub support (optional, for daisy-chain)
HIDUniversal2 HID(&Usb);     // Universal HID parser (supports any game controller)

// ============================================================================
// STATE TRACKING
// ============================================================================

volatile uint8_t deviceConnected = 0;
volatile uint16_t lastVID = 0;
volatile uint16_t lastPID = 0;
volatile uint32_t lastReportTime = 0;

// ============================================================================
// SETUP - INITIALIZE HARDWARE & SERIAL
// ============================================================================

void setup() {
  // Initialize serial communication for debug output
  Serial.begin(115200);
  
  // Wait for serial to initialize (important for Nano with FTDI chips)
  while (!Serial) {
    delay(10);
  }
  
  delay(500);  // Give serial monitor time to start
  
  Serial.println(F("\n\n"));
  Serial.println(F("═══════════════════════════════════════════════════════════"));
  Serial.println(F("  FANATEC USB ADAPTER - DEVICE ENUMERATION SKETCH"));
  Serial.println(F("  Arduino Nano (ATmega328P) + USB Host Shield 2.0"));
  Serial.println(F("═══════════════════════════════════════════════════════════"));
  Serial.println();
  Serial.println(F("Initializing USB Host Shield..."));
  Serial.println();
  
  // Initialize USB Host Shield (MAX3421E via SPI)
  // This will fail if SPI pins are not properly connected
  if (Usb.Init() == -1) {
    Serial.println(F("ERROR: USB Host Shield initialization failed!"));
    Serial.println(F("Check:"));
    Serial.println(F("  - USB Shield is properly stacked on Arduino Nano"));
    Serial.println(F("  - SPI pins (D10-D13) are not bent or broken"));
    Serial.println(F("  - Power pins (+5V, GND) are properly connected"));
    Serial.println(F("  - MAX3421E chip is soldered correctly"));
    Serial.println();
    while (1) {
      digitalWrite(13, HIGH);
      delay(200);
      digitalWrite(13, LOW);
      delay(200);
    }
  }
  
  pinMode(13, OUTPUT);
  digitalWrite(13, LOW);  // Reset LED
  
  Serial.println(F("✓ USB Host Shield initialized successfully"));
  Serial.println(F("  - MAX3421E SPI communication OK"));
  Serial.println(F("  - Ready to detect USB HID devices"));
  Serial.println();
  Serial.println(F("Waiting for USB devices..."));
  Serial.println(F("(Connect USB Handbrake or Shifter to USB Host Shield)"));
  Serial.println();
}

// ============================================================================
// MAIN LOOP - POLL USB & READ REPORTS
// ============================================================================

void loop() {
  // Service USB host controller
  // This must be called regularly (~10ms or faster) to maintain USB communication
  Usb.Task();

  // Low-level USB task-state diagnostic (prints only on change)
  static uint8_t lastUsbState = 0xFF;
  uint8_t usbState = Usb.getUsbTaskState();
  if (usbState != lastUsbState) {
    lastUsbState = usbState;
    Serial.print(F("[USB task state changed] 0x"));
    Serial.println(usbState, HEX);
  }

  // Check if any USB HID device is ready (enumerated and responding)
  if (HID.isReady()) {
    uint16_t currentVID = HID.GetVID();
    uint16_t currentPID = HID.GetPID();

    // Detect new device connection (VID/PID changed)
    if (!deviceConnected || (currentVID != lastVID || currentPID != lastPID)) {
      deviceConnected = 1;
      lastVID = currentVID;
      lastPID = currentPID;
      lastReportTime = 0;

      printDeviceHeader();
    }

    // Reports arrive asynchronously via ParseHIDData(), captured into
    // HID.report/HID.reportLen; HID.reportAvailable flags a new one.
    if (HID.reportAvailable) {
      HID.reportAvailable = false;
      uint16_t reportLen = HID.reportLen;

      // Successfully read a report
      // Print it with timing info to detect polling rate

      uint32_t now = millis();
      uint32_t deltaTime = (lastReportTime == 0) ? 0 : (now - lastReportTime);
      lastReportTime = now;

      // Only print if data changed (avoid spam for static reports)
      static uint8_t lastReport[64];
      static uint16_t lastReportLen = 0;
      uint8_t dataChanged = 0;

      if (reportLen != lastReportLen) {
        dataChanged = 1;
      } else {
        for (uint16_t i = 0; i < reportLen; i++) {
          if (HID.report[i] != lastReport[i]) {
            dataChanged = 1;
            break;
          }
        }
      }

      if (dataChanged) {
        memcpy(lastReport, HID.report, reportLen);
        lastReportLen = reportLen;

        printReportData(HID.report, reportLen, deltaTime);
        digitalWrite(13, HIGH);  // LED on when data received
        delay(20);
        digitalWrite(13, LOW);
      }
    }
  } else {
    // No device connected
    if (deviceConnected) {
      deviceConnected = 0;
      Serial.println();
      Serial.println(F("─ Device disconnected"));
      Serial.println(F("Waiting for next device..."));
      Serial.println();
    }
    
    delay(100);  // Reduce polling rate when no device
  }
  
  delay(5);  // ~200Hz polling rate when device connected
}

// ============================================================================
// HELPER: PRINT DEVICE HEADER ON CONNECTION
// ============================================================================

void printDeviceHeader(void) {
  Serial.println();
  Serial.println(F("═══════════════════════════════════════════════════════════"));
  Serial.print(F("USB Device Connected:"));
  Serial.println();
  Serial.print(F("  VID: 0x"));
  Serial.print(HID.GetVID(), HEX);
  Serial.print(F(" ("));
  Serial.print(HID.GetVID(), DEC);
  Serial.println(F(")"));
  Serial.print(F("  PID: 0x"));
  Serial.print(HID.GetPID(), HEX);
  Serial.print(F(" ("));
  Serial.print(HID.GetPID(), DEC);
  Serial.println(F(")"));
  Serial.println();
  Serial.println(F("Now actuate the device (move stick, press buttons)..."));
  Serial.println(F("Watch how the raw report bytes change."));
  Serial.println();
}

// ============================================================================
// HELPER: PRINT RAW HID REPORT DATA
// ============================================================================

void printReportData(uint8_t* report, uint16_t len, uint32_t deltaTime) {
  // Print timestamp
  Serial.print(F("T="));
  Serial.print(millis());
  Serial.print(F("ms (Δ"));
  Serial.print(deltaTime);
  Serial.print(F("ms) | Len="));
  Serial.print(len);
  Serial.print(F(" | HEX: "));
  
  // Print raw bytes in hexadecimal
  for (uint16_t i = 0; i < len; i++) {
    if (report[i] < 16) Serial.print(F("0"));
    Serial.print(report[i], HEX);
    Serial.print(F(" "));
  }
  
  Serial.println();
  
  // Print raw bytes in decimal (useful for identifying axis ranges)
  Serial.print(F("                             | DEC: "));
  for (uint16_t i = 0; i < len; i++) {
    Serial.print(report[i], DEC);
    Serial.print(F("    "));
  }
  Serial.println();
  
  // Analyze for common patterns
  analyzeReportPattern(report, len);
  Serial.println();
}

// ============================================================================
// HELPER: ANALYZE REPORT FOR COMMON PATTERNS
// ============================================================================

void analyzeReportPattern(uint8_t* report, uint16_t len) {
  Serial.print(F("Analysis: "));
  
  // Look for 16-bit axis values (little-endian)
  // Most common: byte 1 = low byte, byte 2 = high byte
  if (len >= 3) {
    uint16_t val16LE = report[1] | (report[2] << 8);
    Serial.print(F("Bytes[1:2] as LE16="));
    Serial.print(val16LE, DEC);
    Serial.print(F(" | "));
  }
  
  // Look for button bytes (typically 0x00, 0x01, 0x02, 0x03 for HID buttons)
  if (len >= 6) {
    Serial.print(F("Byte[5] as buttons=0x"));
    if (report[5] < 16) Serial.print(F("0"));
    Serial.print(report[5], HEX);
    Serial.print(F("("));
    for (uint8_t bit = 0; bit < 8; bit++) {
      if (report[5] & (1 << bit)) {
        Serial.print(F("B"));
        Serial.print(bit + 1);
        Serial.print(F(" "));
      }
    }
    Serial.print(F(")"));
  }
}

// ============================================================================
// OPTIONAL: DETAILED DEVICE INFORMATION (uncomment to use)
// ============================================================================

/*
// For more detailed device analysis, you can call these functions:

void printDeviceDescriptor(void) {
  // Requires: HID.GetReport() to include descriptor parsing
  // Advanced usage - check USB Host Shield 2.0 documentation
}

void testSPICommunication(void) {
  // Quick SPI test to verify MAX3421E is responding
  Serial.println(F("Testing SPI communication with MAX3421E..."));
  // Implementation depends on USB Host Shield internals
}
*/

// ============================================================================
// TROUBLESHOOTING NOTES
// ============================================================================

/*
COMMON ISSUES & SOLUTIONS:

1. "USB Host Shield initialization failed"
   - Symptom: Error message at startup
   - Cause: SPI pins not connected properly
   - Fix: Check D10-D13, D9 connections to USB Shield
   - Fix: Ensure power pins are connected (+5V, GND)
   - Fix: Try re-seating the shield

2. "Device not detected"
   - Symptom: No output when USB device connected
   - Cause: USB device not recognized as HID
   - Fix: Try connecting to PC first to verify device works
   - Fix: Some devices need specific drivers
   - Note: MAX3421E has current limit (~500mA total)

3. "Intermittent reports or dropped data"
   - Symptom: Random missing bytes or gaps in output
   - Cause: USB power insufficient or noisy
   - Fix: Use separate USB power supply (not self-powered)
   - Fix: Add 1000µF capacitor across +5V and GND

4. "Strange byte values (all FF or 00)"
   - Symptom: Report data not changing
   - Cause: Device not sending reports, or not being polled correctly
   - Fix: Decrease Usb.Task() interval (currently 5ms is good)
   - Fix: Verify device works on PC with game

5. "SPI communication is slow"
   - Symptom: Delays in report updates
   - Cause: SPI clock too slow or cable quality issues
   - Fix: Ensure jumpers to USB Shield are short (<5cm)
   - Fix: Check for loose connections

DEBUGGING:
- Use a logic analyzer on SPI lines (D10-D13) to verify clock
- Use oscilloscope on USB Shield interrupt (D9)
- Check USB device is actively sending data (not polling on demand)
- Monitor power supply voltage stability with multimeter

*/
