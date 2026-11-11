# FanaConnect — Remaining Tasks

Done so far: USB discovery of both devices, firmware, measurement of the
genuine handbrake, sequential and H-pattern shifters, the base's handbrake
input impedance, the finalized Rev A circuit and Rev B board spec, and a clean
compile of the firmware for the Nano (both `FANACONNECT_BOARD` values; see
`Build_Guide.md` §3). The compile check is not a hardware test.

**Nothing in the output stages has yet been tested against a wheel base.**
Section A closes that gap and should be finished before the PCB is ordered.

## A. Before ordering the PCB

| # | Task | Pass condition |
|---|---|---|
| A1 | Reconcile this repo with the bench. The repo was last updated 2026-07-31; later bench work (VBUS trace cut, module wiring) is only partly recorded here. | `Design.md` §3.4 and `Build_Guide.md` §1–2 match the hardware on the bench |
| A2 | Flash the updated firmware. The shifter logic changed: the old code repeated a shift every 150 ms while the lever was held. Not yet run on hardware. | one `SHIFT UP`/`SHIFT DOWN` per pull, however long it is held |
| A3 | Run handbrake and shifter together through a hub on the MAX3421E. Discovery was done one device at a time. | both connect and stay connected for an hour |
| A4 | Fit the MCP6002 buffer; measure the 5 V rail and set `VCC_MV`. | 1.40 V / 4.15 V at RJ12 pin 5, unloaded |
| A5 | Scope the handbrake output ripple. Earlier bench sessions may have tried other filter and resistor values; the values in `Design.md` are the ones to build and confirm. | within the predicted 11–16 mVpp (`Design.md` §3.2); the genuine unit measured 8.59 mVpp for reference only; any change written back to `Design.md` and the PCB spec |
| A6 | Connect to the base; measure pin 5 while connected; calibrate in the Fanatec driver (auto and manual). | same voltages as A4; smooth 0–100 % |
| A7 | Check RJ12 cable orientation by continuity. | adapter pin 1 = base GND on every cable used |
| A8 | Measure the base's pull-up on shifter pins 3, 4, 5: open-circuit voltage and short-circuit current to GND. | values recorded in Verified Findings |
| A9 | Connect the shifter port; confirm shifts in the Fanatec driver; try a 25 ms pulse to find the margin. | one shift per pull at 50 ms |
| A10 | Measure the adapter's total current with both devices active (inline USB meter). | value recorded; sets the Rev B budget |
| A11 | Test on a console. This is the project's goal and has never been tried. | handbrake and shifter work in a console title |

## B. Needed only for specific Rev B features

| # | Task | Needed for |
|---|---|---|
| B1 | Measure how much current RJ12 pin 6 can supply (step a load resistor while watching the voltage). | closing JP1/JP2 (base power) |
| B2 | Measure the current into shifter pins 4/5 in H-pattern mode. | H-pattern firmware |
| B3 | Write H-pattern firmware: DAC driver, `HPAT_EN`, voltage tables from Verified Findings §3.5, extra margin between neutral and the 3/4 gate. | H-pattern support |
| B4 | Measure the Fanatec pedal port: pinout, supply, voltage range and input impedance per axis, with the same method used for the handbrake. | pedal support |
| B5 | Discover the USB pedals' HID report; add a third HID instance and check RAM use. | pedal support |

## C. Rev B bring-up

1. Burn bootloader and fuses over ISP; confirm USB-C upload.
2. Check `+5V_SYS`, `+3V3`, and that no voltage appears on J_HB/J_SH pin 6 with
   JP1/JP2 open.
3. Build with `FANACONNECT_BOARD = BOARD_PCB_REV_B`; set `VCC_MV`.
4. Repeat A3–A6 and A9 on the board.
5. Unpowered-adapter test: with the base on and the adapter off, the base must
   show no shifts and no handbrake fault.

## D. Final build platform (research, not blocking)

No Pro Mini is planned. The Nano is the prototype platform only. The final
product is the custom PCB, and its component list is not yet confirmed.

| # | Task | Pass condition |
|---|---|---|
| D1 | Research moving the final build from the ATmega328P to a Seeed Studio XIAO ESP32-S3 (or a bare ESP32-S3 module). Notes in `pcb/MCU_Research.md`. | a go/no-go written into `MCU_Research.md` |
| D2 | If go: confirm the ESP32-S3 USB host path (ESP-IDF USB host or keep the MAX3421E over SPI), its ADC accuracy for the handbrake measurement, and the 3.3 V GPIO levels for the outputs. | each item answered from the datasheet or on a bench board |
| D3 | If go: re-derive the MCU pin map and firmware timing in the PCB spec, and update `Design.md`. | spec §3.2 and §4 match the chosen part |

## E. Open questions, not blocking

- Handbrake report byte `[3]` moves with the axis; meaning unknown.
- The genuine handbrake never reports above 98–99 %.
- Enclosure.
