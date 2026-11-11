# FanaConnect — Build Guide (Rev A prototype)

Builds the circuit in `Design.md` §3 on perfboard. Do the steps in order; each
ends with a check, and a failed check is cheaper to fix before the next step.

Tools: soldering iron, multimeter, oscilloscope (Hantek 6022BE), inline 6P6C
breakout, PC with the Arduino IDE.

## 1. Prepare the MAX3421E module

1. Find the trace joining the USB socket's VCC pin to the 3.3 V rail and cut
   it.
2. Solder a wire from the USB socket's VCC pin (the module's VBUS) to the
   Nano's 5V pin.
3. Bridge MAX_RST to the module's VCC pad.

Check (unpowered): no continuity between USB socket VCC and module VCC.

## 2. Wire the module to the Nano

| Module | Nano |
|---|---|
| VCC (+ MAX_RST) | 3V3 |
| VBUS | 5V |
| GND | GND |
| SS | D10 |
| MOSI | D11 |
| MISO | D12 |
| CLK | D13 |
| INT | D9 |

Solder these; breadboard jumpers on VCC, MAX_RST and VBUS caused intermittent
faults. Optional but recommended: a 1 kΩ series / 2 kΩ-to-GND divider on each
of SS, MOSI and CLK (`Design.md` §3.4).

Check (powered from USB, nothing plugged into the module):

| Measure | Expect |
|---|---|
| Module VCC to GND | 3.0–3.6 V, and it stays there |
| MAX_RST to GND | same as VCC |
| USB socket VCC to GND | the Nano's 5V rail (write this value down — it is `VCC_MV`) |

## 3. Flash and test USB

1. Arduino IDE: install "USB Host Shield Library 2.0". Board: Arduino Nano.
   Processor: ATmega328P (Old Bootloader) for the clone used here.
   Compile check (arduino-cli 1.6.0, `arduino:avr` 1.8.8, USB Host Shield
   Library 2.0 1.7.0): builds for the prototype and for `BOARD_PCB_REV_B`
   with only unused-parameter warnings. Flash 46 % of 30720 bytes, RAM 32 % of
   2048 bytes. This is a compile check, not a hardware test.
2. In `FanaConnect_Firmware.ino` set `VCC_MV` to the measured rail in
   millivolts. If the MCP6002 is not fitted yet, set `HB_BUFFERED` to 0.
3. Upload and open the serial monitor at 115200 baud.

Check:

| Action | Serial output |
|---|---|
| Reset | `USB Host ready. Waiting for devices...` and the duty pair |
| Plug in handbrake | `Handbrake connected` |
| Plug in shifter | `Shifter connected` |
| Both through the self-powered hub | both lines |
| Pull the shifter and hold it for a second | one `SHIFT UP`, not several |

If init fails or devices never appear, see the symptom table at the end.

## 4. Build the handbrake output stage

MCP6002 DIP-8, notch up, pin 1 top left:

| Pin | Name | Connect to |
|---|---|---|
| 1 | OUT A | pin 2, and 100 Ω → handbrake RJ12 pin 5 |
| 2 | −IN A | pin 1 |
| 3 | +IN A | filter node (10 kΩ from D3; 100 nF to GND) |
| 4 | VSS | GND |
| 5 | +IN B | GND |
| 6 | −IN B | pin 7 |
| 7 | OUT B | pin 6 |
| 8 | VDD | 5V, with 100 nF to GND at the chip |

Handbrake RJ12 pin 1 → GND. Pins 2, 3, 4, 6 unconnected.

Check (base **not** connected, DMM on RJ12 pin 5):

| Handbrake | Expect |
|---|---|
| Released | ≈1.40 V |
| Fully pulled | ≈4.15 V |
| Slow pull | rises smoothly, no steps back |
| USB handbrake unplugged | returns to ≈1.40 V |

Scope, AC-coupled, on pin 5: ripple about 11 mVpp at full pull and 16 mVpp at rest (`Design.md` §3.2). The genuine handbrake measured 8.59 mVpp, so the adapter is expected to be noisier than the genuine unit.

## 5. Build the shifter output stage

A3 → 220 Ω → shifter RJ12 pin 5. A5 → 220 Ω → shifter RJ12 pin 4.
Shifter RJ12 pin 1 → GND. Pins 2, 3, 6 unconnected.

Check (base not connected): with a 10 kΩ resistor from the RJ12 pin to 5V as a
stand-in pull-up, scope the pin — HIGH at rest, one LOW pulse of at least
50 ms per lever pull, back HIGH afterwards.

## 6. Connect to the wheel base

1. With a continuity test through the actual RJ12 cables and the breakout,
   confirm adapter pin 1 reaches base pin 1 (GND) and pin 6 reaches +5 V on
   each port. A reversed cable swaps 1↔6, 2↔5, 3↔4.
2. Power the adapter first, then connect the handbrake port. With the breakout
   inline, pin 5 should still read ≈1.40 V released / ≈4.15 V pulled *while
   connected to the base*.
3. In the Fanatec driver, run a manual handbrake calibration (0 % released,
   100 % pulled). Confirm a smooth 0–100 % response.
4. Connect the shifter port. Confirm the driver shows one upshift and one
   downshift per pull.
5. Play for an hour and watch the serial log for disconnects.

## Symptoms

| Symptom | Likely cause |
|---|---|
| `FATAL: USB Host init failed` | MAX_RST floating, or module VCC not a steady 3.3 V |
| Init result changes between resets | loose VCC or MAX_RST connection |
| Init OK, no device ever appears, device LED dark | VBUS not at 5 V (trace not cut, or wire missing) |
| Init OK, VBUS and VCC correct, still nothing | module damaged by earlier over-voltage; try another. The enumeration sketch in `src/discovery/` prints the USB task state to tell "no attach seen" from "attach seen, enumeration failed" |
| Works with one device, not with two | hub is bus-powered or USB 3.0; use a self-powered USB 2.0 hub |
| Handbrake tops out below 4.15 V | rail lower than `VCC_MV`, or unbuffered on a low rail |
| Handbrake reads ~15 % low only when the base is connected | buffer missing while `HB_BUFFERED` is 1 |
| Base shows a dead zone near 0 % | auto-calibration artifact; calibrate manually |
