# USB Device Discovery & Enumeration Guide

**Purpose:** Reverse-engineer the USB HID report structure for your specific handbrake and shifter devices  
**Prerequisite:** USB_Device_Enumeration_Sketch.ino loaded on Arduino Nano + USB Host Shield  
**Duration:** 1-2 hours per device  
**Output:** Device specifications (VID/PID, report format) for main firmware development

---

## OVERVIEW

Your handbrake and shifter are standard USB HID Game Controller devices, but the exact report format (which bytes contain which data) is device-specific. This guide walks you through discovering:

1. **Vendor ID (VID)** and **Product ID (PID)** - 4-digit hex codes identifying the device
2. **Report Length** - How many bytes are in each report
3. **Report Structure** - Which byte position contains:
   - Brake pressure/axis value
   - Shift up button
   - Shift down button
4. **Value Ranges** - Min/max values for the brake axis (e.g., 0-32768)

---

## PART 1: HARDWARE SETUP

### Prerequisites
- Arduino Nano (ATmega328P) with working USB Host Shield 2.0
- USB Handbrake device
- USB Shifter device
- USB power adapter (5V/1A minimum, USB-micro connector)
- USB cable with micro connector for Serial debugging

### Assembly Checklist
- [ ] USB Host Shield stacked on Arduino Nano (or, if using a breadboard-mounted
      MAX3421E breakout module instead of a stacking shield, see the power
      wiring warning below - it needs three separate connections a shield
      would normally handle for you)
- [ ] SPI pins connected: D10 (SS), D11 (MOSI), D12 (MISO), D13 (SCK), D9 (INT)
- [ ] Power pins connected: +5V and GND
- [ ] Arduino powered via USB micro port
- [ ] Serial monitoring available (Arduino IDE, compatible terminal, or
      `src/discovery/serial_monitor.ps1` - see note below)

> **Breakout-module power wiring (e.g. "UHS mini v2.0"):** if your Host
> Shield is a small breakout board rather than a stacking shield, it exposes
> `VCC`, `MAX_RST`, and `VBUS` as separate pins you must wire yourself:
> - `VCC` -> Nano **3V3** pin, never 5V (MAX3421E absolute max VCC is 4V -
>   wiring this to 5V can permanently damage the chip's USB transceiver)
> - `MAX_RST` -> tied to `VCC` (must not be left floating, or the chip can
>   sit permanently in reset and `Usb.Init()` will fail)
> - `VBUS` -> Nano **5V** pin (this is the separate net that powers the
>   downstream USB device - handbrake/shifter - and is fine at 5V)
>
> Full details are in `docs/Design.md` (section 3.4) and the symptom -> cause
> table is in `docs/Build_Guide.md`.

**Serial monitoring tip:** `arduino-cli monitor` (and some terminal setups)
exit or hang whenever the board resets or the USB-serial adapter drops out,
which happens often while wiring/rewiring a breadboarded Host Shield.
`src/discovery/serial_monitor.ps1` (PowerShell) reconnects automatically
instead of dying:
```
powershell -File src/discovery/serial_monitor.ps1 -Port COM7 -BaudRate 115200
```

### Verification
```
In Arduino IDE:
1. Board: Arduino Nano
2. Processor: ATmega328P
3. Port: COM# (your Arduino's serial port)
4. Upload USB_Device_Enumeration_Sketch.ino
5. Serial Monitor: 115200 baud
```

---

## PART 2: ENUMERATION PROCEDURE

### Step 1: Initial Power-Up (5 minutes)

1. **Open Serial Monitor** (Tools → Serial Monitor, 115200 baud)
2. **Power on Arduino** via USB
3. **Observe startup output:**
   ```
   ═══════════════════════════════════════════════════════════
     FANATEC USB ADAPTER - DEVICE ENUMERATION SKETCH
     Arduino Nano (ATmega328P) + USB Host Shield 2.0
   ═══════════════════════════════════════════════════════════
   
   Initializing USB Host Shield...
   
   ✓ USB Host Shield initialized successfully
     - MAX3421E SPI communication OK
     - Ready to detect USB HID devices
   
   Waiting for USB devices...
   (Connect USB Handbrake or Shifter to USB Host Shield)
   ```

If you see an **ERROR** message:
- Check USB Shield is properly seated
- Verify SPI wire connections (D10-D13, D9)
- Verify power connections (+5V, GND, multiple points)
- Refer to troubleshooting section at end of guide

✓ **Success Indicator:** LED on pin 13 (Nano) should blink when device is detected

---

### Step 2: Connect Handbrake Device (10-15 minutes)

1. **Connect USB Handbrake** to USB Host Shield
2. **Observe Serial Output** - Should show device connection:
   ```
   ═══════════════════════════════════════════════════════════
   USB Device Connected:
     VID: 0xXXXX (XXXXX)
     PID: 0xXXXX (XXXXX)
   
   Now actuate the device (move stick, press buttons)...
   Watch how the raw report bytes change.
   ```

3. **Document the VID/PID:**
   - VID (Vendor ID): **0x________**
   - PID (Product ID): **0x________**

4. **Actuate the Handbrake** slowly while watching Serial Monitor:
   - **Fully released** (counter-clockwise)
   - **25% pressure**
   - **50% pressure**
   - **75% pressure**
   - **100% pressure** (fully engaged/clockwise)

5. **Observe the raw output.** For each actuation, you'll see:
   ```
   T=12345ms (Δ15ms) | Len=8 | HEX: 00 78 00 00 00 00 00 00
                              | DEC: 0 120 0 0 0 0 0 0
   Analysis: Bytes[1:2] as LE16=120 | Byte[5] as buttons=0x00()
   ```

6. **Key Information to Record:**
   - **Report Length:** How many bytes (e.g., 8)
   - **Which byte changes:** Track the brake pressure
   - **Value range:** Note min and max values observed
   - **Decimal vs. Hex:** Values in decimal are easier to work with

7. **Identify the Brake Axis Byte Position:**
   - Watch as you apply pressure to the handbrake
   - One or two consecutive bytes should increase from 0 to a maximum
   - Common patterns:
     - **Single byte (8-bit):** 0x00 → 0xFF (0 → 255)
     - **Two bytes (16-bit, little-endian):** 0x00 0x00 → 0xFF 0x7F (0 → 32767)
     - **Two bytes (16-bit, big-endian):** 0x00 0x00 → 0x7F 0xFF (0 → 32767)

**Example Discovery for Handbrake:**

```
Device: USB Handbrake
VID: 0x0738, PID: 0x4545

Brake Released (100%):
T=1000ms | Len=8 | HEX: 00 00 00 00 00 00 00 00
                  | DEC: 0 0 0 0 0 0 0 0

Brake 50% Pressure:
T=1050ms | Len=8 | HEX: 00 00 80 00 00 00 00 00
                  | DEC: 0 0 128 0 0 0 0 0

Brake 100% (Full):
T=1100ms | Len=8 | HEX: 00 00 FF 00 00 00 00 00
                  | DEC: 0 0 255 0 0 0 0 0

→ Byte[2] contains brake pressure
→ Range: 0-255 (8-bit)
→ 0 = fully released, 255 = fully engaged
```

---

### Step 3: Connect Shifter Device (10-15 minutes)

1. **Disconnect handbrake** (or the sketch will keep reporting old data)
2. **Connect USB Shifter** to USB Host Shield
3. **Observe device connection** in Serial Monitor
4. **Document VID/PID:**
   - VID (Vendor ID): **0x________**
   - PID (Product ID): **0x________**

5. **Press Shift Up Button** while watching Serial Monitor
6. **Press Shift Down Button** while watching Serial Monitor
7. **Note the byte changes** - one or more bits should toggle

**What to look for in button presses:**

HID buttons are typically represented as bit flags in a single byte:
```
Button Byte Example:
Bit 0 (0x01): Button 1
Bit 1 (0x02): Button 2
Bit 2 (0x04): Button 3
...
Bit 7 (0x80): Button 8
```

When you press a button, you'll see that byte change from 0x00 to 0x01 (or 0x02, etc.)

**Example Discovery for Shifter:**

```
Device: USB Shifter
VID: 0x0738, PID: 0x1311

No Buttons Pressed:
T=2000ms | Len=8 | HEX: 00 80 80 00 00 00 00 00
                  | DEC: 0 128 128 0 0 0 0 0

Shift Up Button Pressed:
T=2050ms | Len=8 | HEX: 00 80 80 00 00 00 01 00
                  | DEC: 0 128 128 0 0 0 1 0

Shift Down Button Pressed:
T=2100ms | Len=8 | HEX: 00 80 80 00 00 00 02 00
                  | DEC: 0 128 128 0 0 0 2 0

→ Byte[6] contains button flags
→ Bit 0 (value 0x01) = Shift Up
→ Bit 1 (value 0x02) = Shift Down
```

---

## PART 3: DETAILED BYTE-BY-BYTE ANALYSIS

Once you've identified which bytes change, create a detailed map:

### Standard HID Game Controller Report Format

Most HID game controllers follow this pattern:

```
Byte 0:   Report ID (often 0, may be omitted)
Byte 1:   X-Axis (left/right stick)
Byte 2:   Y-Axis (up/down stick)
Byte 3:   Z-Axis (throttle/rudder)
Byte 4:   Rx-Axis (second right stick horizontal)
Byte 5:   Ry-Axis (second right stick vertical)
Byte 6:   Hat Switch (D-pad as 4-bit value) + Buttons (upper 4 bits)
Byte 7+:  Additional buttons, triggers, etc.
```

Your devices likely deviate from this, so you need to map the actual layout.

### Create a Device Map

For **Handbrake**, record:

```
Device: USB Handbrake
VID: 0x______ | PID: 0x______

Report Structure:
┌─────────────────────────────────────────────────┐
│ Byte │ Purpose           │ Min Value │ Max Value │
├─────────────────────────────────────────────────┤
│  0   │ (unknown)         │    0      │    0      │
│  1   │ (unknown)         │    0      │    0      │
│  2   │ BRAKE PRESSURE    │    0      │    255    │
│  3   │ (unknown)         │    0      │    0      │
│ ... │                   │           │           │
└─────────────────────────────────────────────────┘

Analysis:
- Report Length: 8 bytes
- Brake Axis: Byte 2 (8-bit unsigned, 0-255)
- Mapping for Fanatec (verified target range, delivered voltage once
  connected to the base — see
  docs/analysis/FanaConnect_Verified_Findings.md Section 4.2.1 for the
  ~54kΩ input-loading compensation baked into these duty values):
  0-255 → 1.4-4.15V delivered
  * 0   → 85/255 duty (~1.66V unloaded → ~1.4V delivered)
  * 127 → ~168/255 duty (~2.78V delivered)
  * 255 → 251/255 duty (~4.92V unloaded → ~4.15V delivered)
```

For **Shifter**, record:

```
Device: USB Shifter
VID: 0x______ | PID: 0x______

Report Structure:
┌───────────────────────────────────────────────────┐
│ Byte │ Purpose           │ Bit │ Function         │
├───────────────────────────────────────────────────┤
│  0   │ (unused)          │  -  │                  │
│  6   │ Button Flags      │  0  │ SHIFT UP         │
│      │                   │  1  │ SHIFT DOWN       │
│      │                   │ 2-7 │ (unused)         │
└───────────────────────────────────────────────────┘

Analysis:
- Report Length: 8 bytes
- Shift Up: Byte 6, Bit 0 (check with: if (data[6] & 0x01))
- Shift Down: Byte 6, Bit 1 (check with: if (data[6] & 0x02))
```

---

## PART 4: VERIFICATION & VALIDATION

### Cross-Check Your Findings

1. **Run the sketch for 10 minutes** with each device
2. **Verify the same byte positions always contain the same data**
3. **Test extreme values:**
   - Brake: Fully released and fully engaged
   - Shifter: Hold each button separately, then both (may be impossible, but note)

### Common Gotchas

| Issue | Solution |
|-------|----------|
| Bytes seem random | Device may have sleep mode, try moving it more |
| Some bytes always 0x80 | These are centering values for unused axes, ignore |
| Report length varies | Device may send variable-length reports, note the patterns |
| Values inverted (0xFF = released) | Need to invert in firmware (map 0xFF→0, 0x00→255) |

---

## PART 5: DOCUMENTATION TEMPLATE

### HANDBRAKE DEVICE DATASHEET

```
═══════════════════════════════════════════════════════════
DEVICE: USB Handbrake
═══════════════════════════════════════════════════════════

USB IDENTIFICATION:
  Vendor ID (VID):    0x____________
  Product ID (PID):   0x____________
  Device Name:        ________________________

HID REPORT STRUCTURE:
  Report Length:      _____ bytes
  Polling Rate:       ~_____ ms between reports
  
  BRAKE PRESSURE:
    Byte Position:    _____
    Bit Range:        0-_____ (0 = released, _____ = full)
    Data Type:        [ ] 8-bit unsigned
                      [ ] 16-bit unsigned (LE)
                      [ ] 16-bit unsigned (BE)
                      [ ] 16-bit signed (LE)
                      [ ] Other: ___________
    
    Tested Values:
    - Released:   0x_______ (_________ decimal)
    - 25%:        0x_______ (_________ decimal)
    - 50%:        0x_______ (_________ decimal)
    - 75%:        0x_______ (_________ decimal)
    - Full:       0x_______ (_________ decimal)
    
    Range: _________ to _________

UNUSED BYTES:
  (Describe any constant/ignored bytes, e.g., "Bytes 0,1,4,5,6,7 are always 0x00")

ADDITIONAL NOTES:
  ________________________________________________________________
  ________________________________________________________________

VERIFICATION TIMESTAMP: _____________
```

### SHIFTER DEVICE DATASHEET

```
═══════════════════════════════════════════════════════════
DEVICE: USB Shifter (Sequential)
═══════════════════════════════════════════════════════════

USB IDENTIFICATION:
  Vendor ID (VID):    0x____________
  Product ID (PID):   0x____________
  Device Name:        ________________________

HID REPORT STRUCTURE:
  Report Length:      _____ bytes
  Polling Rate:       ~_____ ms between reports
  
  SHIFT UP BUTTON:
    Byte Position:    _____
    Bit Position:     _____ (0-7)
    Activation Value: 0x_______ or 0b_________
    
  SHIFT DOWN BUTTON:
    Byte Position:    _____
    Bit Position:     _____ (0-7)
    Activation Value: 0x_______ or 0b_________
    
  TEST RESULTS:
    Button Up Pressed:   0x______ (Byte[_] & 0x____)
    Button Down Pressed: 0x______ (Byte[_] & 0x____)
    Both Pressed:        0x______ (simultaneous possible: Y/N)

UNUSED BYTES:
  (Describe any constant/ignored bytes)

ADDITIONAL NOTES:
  ________________________________________________________________
  ________________________________________________________________

VERIFICATION TIMESTAMP: _____________
```

---

## PART 6: TROUBLESHOOTING

### "USB Host Shield initialization failed"

**Symptoms:** Error at startup
```
ERROR: USB Host Shield initialization failed!
Check:
  - USB Shield is properly stacked on Arduino Nano
  - SPI pins (D10-D13) are not bent or broken
  ...
```

**Solutions:**
1. Visually inspect USB Shield and Arduino alignment
2. Check each SPI pin with multimeter (continuity to shield)
3. Reseat the shield completely
4. Try a different USB Shield (may be defective)
5. Check Arduino isn't damaged (try example sketches without shield)
6. **If using a breakout module (not a stacking shield):** this was the
   actual root cause the last time this was debugged (2026-07-22), twice:
   - `MAX_RST` left floating/unconnected - chip sits in permanent reset.
     Tie it to `VCC`.
   - `VCC` not receiving a stable ~3.3V (e.g. still wired to 5V, or a
     loose breadboard connection). Multimeter it - should read close to
     3.3V, not 3.9V+ and not 5V.
   - If init succeeds on some resets but fails on others, suspect a loose
     jumper on `VCC` or `MAX_RST` rather than a deeper fault - reseat or
     solder it.
   - See `docs/Design.md` (section 3.4) for the power wiring and
     `docs/Build_Guide.md` for the symptom table.

---

### "Devices never enumerate, no device power LED"

**Symptoms:** Shield initializes fine, but no `USB Device Connected`
banner ever appears for any device tried, and the connected device's own
power LED doesn't light.

**Solutions:**
1. **Check VBUS wiring (breakout modules only):** `VBUS` is a separate
   pin from `VCC` - it's the actual USB-socket +5V pin that powers the
   downstream device. Multimeter it; should read ~5V. If it's floating,
   low, or unwired, jumper it to the Nano's 5V pin (not 3V3 - that pin is
   for `VCC` only, see above).
2. **If VBUS and VCC both check out correctly and it's still not
   enumerating for ANY device tried:** the sketch includes a low-level
   diagnostic - it prints `Usb.getUsbTaskState()` every time it changes.
   If that value never leaves `0x12` (`USB_DETACHED_SUBSTATE_WAIT_FOR_DEVICE`)
   no matter what's plugged in, the MAX3421E's analog USB-sensing front end
   isn't detecting bus activity at all. This can happen even when
   `Usb.Init()` succeeds, because Init only exercises the digital SPI
   register interface, not the analog USB sense path. If this chip
   previously had `VCC` wired to 5V (exceeding its 4V absolute maximum)
   at any point, this is the likely explanation, and the fix is a
   replacement module rather than further wiring changes.

---

### "Device not detected after connection"

**Symptoms:** No output when USB device connected, LED doesn't blink

**Solutions:**
1. **Verify device works on PC:**
   - Connect to computer's USB port
   - Open Device Manager (Windows) or System Report (Mac)
   - Device should appear as HID Game Controller
   - If not, device may not be HID compliant

2. **Check USB power:**
   - MAX3421E on shield requires proper power
   - Measure +5V on shield with multimeter
   - Should be clean 5V ± 0.5V
   - Add 1000µF capacitor if voltage is unstable

3. **Try alternate USB port on shield:**
   - Some shields have multiple USB ports
   - A-type male port or micro USB port
   - Swap if possible

4. **Check USB cable quality:**
   - Use a known-good USB cable
   - Avoid long, thin, or old cables
   - Data lines may be damaged

---

### "Intermittent or incomplete reports"

**Symptoms:** Reports appear, then disappear, or bytes are missing

**Solutions:**
1. **Increase USB polling in sketch:**
   Change `delay(5)` to `delay(1)` in main loop

2. **Reduce serial output rate:**
   Only changed data is printed (already optimized in sketch)

3. **Check power stability:**
   - Add large capacitor (1000µF) across +5V/GND
   - Use separate USB power supply (not computer's port)

4. **Verify cable connections:**
   - Short wires only (<5cm)
   - Avoid routing near RF sources
   - Shield may need grounding to Arduino GND

---

### "Values seem random or don't match actuation"

**Symptoms:** Byte values don't correlate with device movement

**Solutions:**
1. **Device may have different modes:**
   - Some devices support multiple protocols
   - May need to press mode button (check device manual)
   - Try both Boot Protocol and Report Protocol modes

2. **Report may include multiple devices in one interface:**
   - Some combo units send multiple reports
   - Filter by checking constant bytes

3. **Data might be valid but non-obvious:**
   - Some axes use signed values (can be negative)
   - Some use different bit-widths (10-bit, 12-bit)
   - Try interpreting bytes differently

---

### "Sketch compiles but Arduino IDE shows serial port errors"

**Symptoms:** Upload works but Serial Monitor won't connect

**Solutions:**
1. **FTDI driver issue (common on Nano clones):**
   - Install CH340 or FTDI drivers
   - Search "Arduino Nano clone drivers" + your OS

2. **Baud rate mismatch:**
   - Ensure Serial Monitor is set to 115200
   - Check Tools → Serial Port shows correct COM port

3. **Power issue:**
   - Try different USB cable
   - Try different USB port on computer

---

## PART 7: NEXT STEPS

Once you have successfully documented both devices:

1. **Create two device datasheets** (use templates above)
2. **Record all VID/PID values** in a text file
3. **Note exact byte positions** for brake and buttons
4. **Measure value ranges** (0-255, 0-32768, etc.)
5. **Move to Phase 2: Main Firmware Development**

Your enumeration data will drive the HID parsing code in the main firmware.

---

## REFERENCE

### HID Report Data Types (Common)

| Type | Range | Example |
|------|-------|---------|
| 8-bit unsigned | 0-255 | 0x00 → 0xFF |
| 8-bit signed | -128 to +127 | 0x00 → 0x7F (positive) |
| 16-bit LE unsigned | 0-65535 | 0x00 0x00 → 0xFF 0xFF |
| 16-bit LE signed | -32768 to +32767 | 0x00 0x00 → 0xFF 0x7F |

### Hex-to-Decimal Quick Reference

| Hex | Dec | Hex | Dec | Hex | Dec |
|-----|-----|-----|-----|-----|-----|
| 0x00 | 0 | 0x40 | 64 | 0x80 | 128 |
| 0x01 | 1 | 0x7F | 127 | 0xFF | 255 |
| 0x10 | 16 | 0x7F | 127 | 0x0100 | 256 |

### Bit Manipulation Cheat Sheet

```cpp
// Check if bit N is set in byte B:
if (B & (1 << N)) { /* bit is set */ }

// Set bit N in byte B:
B |= (1 << N);

// Clear bit N in byte B:
B &= ~(1 << N);

// Examples:
if (buttonByte & 0x01) { /* Button 1 pressed */ }
if (buttonByte & 0x02) { /* Button 2 pressed */ }
if (buttonByte & 0x04) { /* Button 3 pressed */ }
```

---

**Document Version:** 1.0  
**Date:** June 2026  
**Status:** Production Ready
