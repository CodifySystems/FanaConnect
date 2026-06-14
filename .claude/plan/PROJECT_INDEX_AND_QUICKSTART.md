# Fanatec USB Adapter - Project Documentation Index

**Project Status:** Pre-Development | **Phase:** 1 (USB Device Discovery)  
**Created:** June 2026 | **For:** Expert Embedded Systems Engineer

---

## 📋 DOCUMENT OVERVIEW

You have been provided with a complete technical documentation package for implementing a USB-to-Fanatec RJ12 adapter using Arduino Nano and USB Host Shield 2.0. Here's what you have:

### Core Documentation (Read in This Order)

| # | Document | Purpose | Read Time |
|---|----------|---------|-----------|
| 1 | **PROJECT_INDEX_AND_QUICKSTART.md** (this file) | Navigation guide and quick-start | 10 min |
| 2 | **Fanatec_USB_Adapter_Scope.md** | Complete project scope and architecture | 30 min |
| 3 | **Fanatec_USB_Adapter_Technical_Implementation.md** | Detailed technical specs (sections 1-13) | 45 min |
| 4 | **Pinout_Quick_Reference.txt** | Hardware pinout and wiring diagrams | 15 min |

### Phase 1: USB Device Discovery (START HERE)

| # | Document | Purpose | Phase | Timeline |
|---|----------|---------|-------|----------|
| **Phase 1A** | **USB_Device_Enumeration_Sketch.ino** | Complete, working enumeration sketch | Discovery | 1-2 hrs |
| **Phase 1B** | **USB_Device_Discovery_Guide.md** | Step-by-step discovery procedure | Discovery | 1-2 hrs |
| **Phase 1C** | **Device_Discovery_Worksheet.txt** | Printable worksheet for documentation | Discovery | 30 min |

### Support Materials

| Document | Purpose | Reference |
|----------|---------|-----------|
| Pinout_Quick_Reference.txt | Hardware assembly diagram and pin assignments | Always handy |
| Fanatec_USB_Adapter_Scope.md (Section 6-10) | Testing protocols, troubleshooting, BoM | Development phase |

---

## 🚀 QUICK START (5 MINUTES)

### What You Need to Do (This Week)

```
PHASE 1: USB DEVICE DISCOVERY (3-4 hours)
├─ Step 1: Load USB_Device_Enumeration_Sketch.ino onto Arduino Nano
├─ Step 2: Connect USB Handbrake → Read VID/PID and report structure
├─ Step 3: Document findings using Device_Discovery_Worksheet.txt
├─ Step 4: Connect USB Shifter → Read VID/PID and report structure
├─ Step 5: Document findings using Device_Discovery_Worksheet.txt
└─ Deliverable: Two completed worksheets with device specifications

RESULT: You'll have exact byte-for-byte map of your devices
        → Ready for Phase 2 (main firmware)
```

### Files to Use Right Now

1. **USB_Device_Enumeration_Sketch.ino**
   - Load onto your Arduino Nano immediately
   - This is the most critical file for Phase 1
   - No modifications needed; it's complete and ready

2. **Device_Discovery_Worksheet.txt**
   - Print this document or view digitally
   - Fill in as you run the enumeration sketch
   - Required to document your specific devices

3. **USB_Device_Discovery_Guide.md**
   - Read alongside your enumeration
   - Explains what to look for in serial output
   - Provides troubleshooting if things don't work

---

## 📊 PROJECT STRUCTURE

```
Fanatec USB Adapter Project
│
├── PHASE 1: USB DEVICE DISCOVERY (You are here)
│   ├── USB_Device_Enumeration_Sketch.ino ......... Load this on Arduino
│   ├── USB_Device_Discovery_Guide.md ............ Follow these steps
│   ├── Device_Discovery_Worksheet.txt ........... Document findings
│   └── Pinout_Quick_Reference.txt ............... Hardware reference
│
├── PHASE 2: HID PARSING & PROTOCOL IMPLEMENTATION (Next week)
│   ├── Main firmware sketch (to be created)
│   ├── Device-specific HID parser
│   └── Fanatec RJ12 output driver
│
├── PHASE 3: HARDWARE INTEGRATION & TESTING (Week 3-4)
│   ├── Physical assembly (RJ12 connectors, resistors)
│   ├── GPIO timing validation (oscilloscope)
│   ├── Handbrake PWM calibration
│   └── Full system integration testing
│
└── PHASE 4: PRODUCTION & GAME TESTING
    ├── Final firmware cleanup
    ├── Extended play session testing
    └── Enclosure assembly (optional)

Timeline: 4 weeks total, 1-2 weeks per phase
```

---

## 🔧 YOUR HARDWARE CHECKLIST

Before starting Phase 1, verify you have:

### Essential
- [ ] Arduino Nano (ATmega328P) - preferably with FTDI serial chip
- [ ] USB Host Shield 2.0 (Mini version compatible)
- [ ] USB-micro cable for Arduino power
- [ ] USB power adapter (5V/1A minimum)
- [ ] Working USB Handbrake device
- [ ] Working USB Shifter device

### Recommended (for Phase 2+)
- [ ] 6 × 1kΩ resistors (GPIO current limiting)
- [ ] 2 × RJ12 connectors (6P6C female)
- [ ] RJ12 cable (6-wire, stranded) - ~2 meters
- [ ] 10nF capacitor (analog filtering)
- [ ] 1µF capacitor (power filtering)
- [ ] 1000µF capacitor (power supply decoupling)

### Tools
- [ ] Serial monitor (Arduino IDE, PuTTY, or similar) - 115200 baud
- [ ] Multimeter (for voltage/continuity checking in Phase 3)
- [ ] Oscilloscope (optional, for precise timing validation)

---

## 📖 DOCUMENTATION QUICK REFERENCE

### Fanatec Protocol Specifications

**Shifter Port (RJ12):**
```
Pin 1: GND      (Ground)
Pin 3: SEL      (Selector - HIGH for sequential)
Pin 4: DWN      (Shift Down - active LOW)
Pin 5: UP       (Shift Up - active LOW)
Pin 6: +5V      (Power)

Logic: Pins 4 & 5 are pulled HIGH internally
       Drive LOW (SHORT to GND) to signal a shift
       Release to INPUT (float) to deactivate
```

**Handbrake Port (RJ12):**
```
Pin 1: GND      (Ground)
Pin 2: GND      (Ground, optional)
Pin 5: AOUT     (Analog 0V-5V)
Pin 6: +5V      (Power)

Signal: 0.4V = fully released
        5.0V = fully engaged
        Auto-calibrates on startup
```

### Arduino Nano Pinout (for Fanatec)

```
Shifter:
  A3 → RJ12 Pin 5 (Shift Up)      [via 1kΩ resistor]
  A5 → RJ12 Pin 4 (Shift Down)    [via 1kΩ resistor]
  GND → RJ12 Pin 1 (Ground)

Handbrake:
  A0 → RJ12 Pin 5 (Analog signal) [via 1kΩ resistor]
  GND → RJ12 Pin 1 (Ground)

USB Host Shield (SPI - fixed):
  D10: SS   (Slave Select)
  D11: MOSI (Data to shield)
  D12: MISO (Data from shield)
  D13: SCK  (Serial clock)
  D9: INT   (Interrupt)
```

### Key Numbers

| Parameter | Spec | Notes |
|-----------|------|-------|
| **Shifter Pulse** | 40-100ms | Recommended: 50-75ms |
| **Shifter Debounce** | 100ms min | Between shifts |
| **Handbrake Min Voltage** | 0.4V | Prevents recalibration |
| **Handbrake Max Voltage** | 5.0V | Full engagement |
| **Shifter Poll Rate** | 10ms max | For responsive input |
| **Handbrake Poll Rate** | 50ms typical | Every 50ms update |
| **ADC Resolution** | 10-bit (0-1023) | Arduino Nano ADC |
| **PWM Frequency** | 15kHz+ | If using PWM output |
| **SPI Clock** | Max 10MHz | MAX3421E limitation |

---

## 🎯 SUCCESS CRITERIA FOR PHASE 1

You've successfully completed Phase 1 when:

- [ ] USB Host Shield initializes without errors
- [ ] Handbrake device detected and VID/PID recorded
- [ ] Shifter device detected and VID/PID recorded
- [ ] Handbrake brake pressure byte identified and range documented
- [ ] Shifter shift-up button byte and bit position identified
- [ ] Shifter shift-down button byte and bit position identified
- [ ] All findings documented in Device_Discovery_Worksheet.txt
- [ ] No USB communication errors observed
- [ ] Serial output is clear and consistent

---

## ⚠️ COMMON MISTAKES (Avoid These)

| Mistake | Impact | Prevention |
|---------|--------|-----------|
| Wrong baud rate in serial monitor | Can't read output | Always use 115200 |
| USB Shield not properly seated | USB init fails | Check alignment and power |
| SPI wires too long (>10cm) | Communication errors | Keep jumpers short |
| Loose ground connections | Intermittent failures | Multiple GND points |
| Trying to test both devices simultaneously | Confusing output | Test one at a time |
| Not printing to worksheet immediately | Data loss | Document as you go |
| Assuming report format (don't guess) | Wrong calibration | Verify every byte position |

---

## 🔗 EXTERNAL REFERENCES

### Essential GitHub Repositories
- **USB Host Shield Library:** https://github.com/felis/USB_Host_Shield_2.0
  - Examples: `/examples/HID/` folder
  - Documentation: Library wiki on GitHub
  
- **Fanatec Pinout Documentation:** https://github.com/FendtXerion3800/Fanatec-Pinout/wiki
  - Shifter specifications
  - Handbrake specifications
  - Auto-calibration behavior

### Microchip Documentation
- **ATmega328P Datasheet** - GPIO, PWM, ADC specs
- **SPI Physical Layer Spec** - MAX3421E timing

### Arduino Resources
- **Arduino Language Reference:** https://www.arduino.cc/reference/
- **Serial Communication:** https://www.arduino.cc/en/Guide/Environment

---

## 💾 KEEPING ORGANIZED

### Folder Structure (Recommended)

```
Fanatec_USB_Adapter/
├── Documentation/
│   ├── PROJECT_INDEX_AND_QUICKSTART.md
│   ├── Fanatec_USB_Adapter_Scope.md
│   ├── Fanatec_USB_Adapter_Technical_Implementation.md
│   ├── Pinout_Quick_Reference.txt
│   ├── USB_Device_Discovery_Guide.md
│   └── Device_Discovery_Worksheet.txt (your filled version)
│
├── Sketches/
│   ├── Phase_1_USB_Device_Enumeration_Sketch.ino
│   ├── Phase_2_HID_Parser_And_Fanatec_Output.ino (Phase 2)
│   └── Utilities/
│       └── (debug sketches, if any)
│
├── Hardware/
│   ├── Arduino_Nano_Pinout_Map.txt
│   ├── RJ12_Connector_Wiring_Diagram.txt
│   └── BOM.txt (Bill of Materials)
│
├── Test_Results/
│   ├── Device_Discovery_Data.txt
│   ├── Phase_2_GPIO_Timing_Tests.txt (Phase 3)
│   └── Phase_3_Game_Testing_Log.txt (Phase 4)
│
└── Notes/
    └── Development_Log.txt
```

---

## 📅 WEEKLY PROGRESS TEMPLATE

Use this to track your progress:

```
WEEK 1: Phase 1 - USB Device Discovery
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Monday:   [ ] Load enumeration sketch
          [ ] Test USB Shield initialization
          [ ] Start handbrake enumeration

Tuesday:  [ ] Complete handbrake characterization
          [ ] Document VID/PID
          [ ] Identify brake pressure byte

Wednesday: [ ] Test shifter device
           [ ] Document shift button positions
           [ ] Complete Device_Discovery_Worksheet.txt

Thursday: [ ] Verify all findings
          [ ] Cross-check byte positions
          [ ] Prepare for Phase 2

Friday:   [ ] Review documentation
          [ ] Back up all findings
          [ ] Plan Phase 2 implementation
```

---

## 🆘 GETTING HELP

If you encounter issues:

1. **Check the troubleshooting section** in USB_Device_Discovery_Guide.md (Part 6)
2. **Review the GitHub issues** on felis/USB_Host_Shield_2.0 repository
3. **Verify hardware connections** using Pinout_Quick_Reference.txt
4. **Check serial monitor output** for specific error messages
5. **Test SPI communication** separately if USB Init fails

---

## ✅ READY TO START?

### Your Next Action (Right Now)

1. **Print or bookmark** USB_Device_Discovery_Guide.md
2. **Download and open** USB_Device_Enumeration_Sketch.ino in Arduino IDE
3. **Print** Device_Discovery_Worksheet.txt (1-2 pages)
4. **Connect** USB Shield to Arduino and Arduino to power
5. **Load** the enumeration sketch
6. **Open** Serial Monitor at 115200 baud
7. **Connect** your USB Handbrake
8. **Follow** USB_Device_Discovery_Guide.md, Part 2 (Enumeration Procedure)

---

## 📧 DOCUMENT VERSIONS

| File | Version | Date | Status |
|------|---------|------|--------|
| PROJECT_INDEX_AND_QUICKSTART.md | 1.0 | June 2026 | Production |
| Fanatec_USB_Adapter_Scope.md | 1.0 | June 2026 | Production |
| Fanatec_USB_Adapter_Technical_Implementation.md | 2.0 | June 2026 | Production |
| USB_Device_Enumeration_Sketch.ino | 1.0 | June 2026 | Production |
| USB_Device_Discovery_Guide.md | 1.0 | June 2026 | Production |
| Device_Discovery_Worksheet.txt | 1.0 | June 2026 | Production |
| Pinout_Quick_Reference.txt | 1.0 | June 2026 | Production |

---

## 🎓 LEARNING OUTCOMES

By completing this project, you will have:

✓ Deep understanding of USB HID protocol (game controllers)  
✓ Practical experience with Arduino SPI communication  
✓ Knowledge of Fanatec wheel base integration  
✓ Experience with real-time GPIO control and analog I/O  
✓ Skills in reverse-engineering hardware protocols  
✓ Portfolio of a complete embedded systems project  

---

**Good luck with your project! You have everything you need.**

*Questions? Review the relevant section in the documentation index above.*

---

**Document:** PROJECT_INDEX_AND_QUICKSTART.md  
**Version:** 1.0  
**Status:** Production Ready  
**Last Updated:** June 2026
