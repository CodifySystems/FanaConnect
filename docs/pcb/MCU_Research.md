# MCU research: Arduino Nano prototype → final build

Status: **research note, no decision.** The PCB spec (`FanaConnect_PCB_Spec.md`
§3.2) still specifies the ATmega328P. This note records what would change if
the final board used a Seeed Studio XIAO ESP32-S3 (or a bare ESP32-S3 module
with the same chip). Tracked as Remaining_Tasks D1–D3.

## Context

- The Nano and the UHS mini module are the prototype platform only. No Pro Mini
  is planned. The final product is the custom PCB, and its component list is
  not yet confirmed.
- The XIAO is a finished board with a USB-C port, a 3.3 V logic level and a
  LiPo charger, so it would most likely be used as a module on the PCB or as
  a reference for the ESP32-S3 layout, not as a drop-in part.

## Why look at it

- **3.3 V logic.** The ESP32-S3 I/O is 3.3 V, which removes the 5 V-to-MAX3421E
  SPI problem in `Design.md` and the level translators in PCB spec §3.3. The
  MAX3421E's VL and the SPI pins would share one 3.3 V rail.
- **More capable MCU.** More flash and RAM than the ATmega328P (2 KB RAM is
  currently 32 % used by the firmware).
- **Native USB.** The S3 has its own USB peripheral, which could replace the
  CH340C/CP2102N USB-UART bridge in spec §3.2 for programming.

## Risks and open questions

1. **USB host stack.** The firmware uses the USB Host Shield Library 2.0,
   which is written for AVR and does not run on the ESP32. Options:
   - keep the MAX3421E over SPI and port the library to Arduino-ESP32 (the
     spec's current hardware stays the same); or
   - use ESP-IDF's native USB host with HID class support, which removes the
     MAX3421E but needs a new host stack and re-testing of both devices
     through the hub.
   Forum evidence (Seeed thread 295018, reply by PJ_Glasso, 2026-02-11)
   says the opposite of a shared port: *"A single physical USB-C port can't be
   your PC debug/program link and a USB Host port to a peripheral at the same
   time"*, and recommends *"keep USB-C for programming ... use a separate USB
   host connector"*. The same post also says a host port needs 5 V on VBUS
   from outside the XIAO (*"it typically doesn't magically become a powered
   host port"*). The post's own demo runs host on the USB-C jack, which is
   inconsistent with its advice. Treat this as anecdotal, not a datasheet
   fact. The XIAO's native USB pins are GPIO19 (D−) and GPIO20 (D+).
   This points to the same split the PCB spec already uses: USB-C for
   power/programming, and a separate, MAX3421E-driven host port on the hub.
   **Design consequence:** programming and host mode never need to run on
   one port, because the MAX3421E does all host work. The only case that
   needs one port to do both is an ESP32 native-USB host, which this design
   doesn't use. That path stays a question only if option 1 above is dropped.
2. **Analog measurement.** The handbrake calibration uses the Nano's 10-bit
   ADC (`HB_BUFFERED`, `VCC_MV`). The ESP32-S3 ADC is 12-bit but nonlinear and
   needs its calibration curve. Re-measure the handbrake voltage table on the
   new part before trusting it.
3. **Outputs.** The handbrake and shifter output stages were designed for a
   5 V rail (VCC_MV, 1400/4150 mV targets). The S3's GPIO is 3.3 V and not 5 V
   tolerant, so the output design needs re-deriving. The DAC for H-pattern
   (spec §3.7) is external, so it would not depend on the MCU having an
   on-chip DAC. Confirm in the datasheet whether the S3 has one anyway.
4. **Pin map.** Spec §4 (ATmega pin map) and the firmware's pin constants
   would need a full redo. The XIAO's pins are not the same as the Nano's, and
   the XIAO Plus pinout differs from the original board, so do not copy pinouts
   between them.
5. **Power.** The XIAO's onboard LiPo charger does not belong on the custom
   PCB unless a battery is planned. The PCB is USB-C powered.
6. **Module vs. chip.** Using a bare ESP32-S3 module on the custom board
   means a different footprint, a different antenna layout and no bootloader
   from the XIAO. Assess whether the XIAO's form factor is worth the cost.

## Sources

- [Ameridroid XIAO ESP32-S3 listing](https://ameridroid.com/products/xiao-esp32-s3): board specs.
- [CNX Software, XIAO ESP32S3 announcement](https://www.cnx-software.com/2023/03/22/xiao-esp32s3-tiny-esp32-s3-wifi-4-and-ble-5-0-module-for-iot-ai-robotics/): module overview.
- [Seeed Wiki, XIAO ESP32-S3 pin multiplexing](https://wiki.seeedstudio.com/xiao_esp32s3_pin_multiplexing/): pin mapping (not yet read in full).
- [Seeed forum, "How to develop a USB Host device with the XIAO ESP32-S3", reply #5 by PJ_Glasso, 2026-02-11](https://forum.seeedstudio.com/t/how-to-develop-a-usb-host-device-with-the-xiao-esp32-s3/295018/5): anecdotal; recommends a separate host connector and external VBUS power.

These are secondary sources. Verify each claim above against the Seeed wiki
and the ESP32-S3 datasheet before a decision.

## Decision

Not decided. Go/no-go requires D2 (USB host path, ADC, 3.3 V output levels)
answered from the datasheet or on a bench board.
