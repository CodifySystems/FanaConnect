# FanaConnect

FanaConnect is a hardware and firmware design project for a USB-to-Fanatec adapter that enables USB handbrakes and sequential shifters to be recognized by Fanatec wheel bases and compatible simulators.

## Project Overview

This project targets an Arduino Nano with a USB Host Shield 2.0 Mini to translate standard USB HID input devices into the Fanatec RJ12 protocol.

The adapter is designed for use with Fanatec-compatible devices such as DD1, DD2, CSL DD, and related wheel bases. It allows unsupported USB peripherals to appear as native Fanatec accessories by converting USB button and axis data into the expected Fanatec shifter and handbrake signals.

## Key Goals

- Bridge USB handbrakes and sequential shifters to Fanatec wheel bases
- Support console-capable Fanatec protocol paths, not just PC-only USB devices
- Maintain low latency and reliable input behavior for sim racing
- Keep the hardware compact, portable, and budget-friendly
- Use existing Arduino Nano + USB Host Shield hardware

## Hardware Architecture

The current design is based on:

- Arduino Nano (ATmega328P)
- USB Host Shield 2.0 Mini (MAX3421E)
- Fanatec RJ12 connectors for shifter and handbrake ports
- Optional 5V supply from USB or Fanatec base

### Signal mapping

- Fanatec shifter pins use digital GPIO outputs with active-low pulses for shift up/down
- Fanatec handbrake uses a 0–5V analog output to represent brake position
- The USB Host Shield handles USB enumeration and HID report parsing over SPI

## Documentation

The project includes detailed planning and implementation notes in the `docs/` folder:

- `docs/Fanatec_USB_Adapter_Scope.md` — project scope, goals, constraints, and high-level design
- `docs/Fanatec_USB_Adapter_Technical_Implementation.md` — deeper technical architecture, USB host integration, HID discovery, and protocol translation
- `docs/schematics/Pinout_Quick_Reference.txt` — RJ12 pinouts, Arduino Nano pin assignments, wiring, and signal behavior

## Repository Structure

- `README.md` — this summary
- `docs/` — project planning and technical documentation
- `docs/schematics/` — pinout and wiring reference
- `src/discovery/identifier.cpp` — placeholder source for device discovery or firmware code

## Current Status

The repository currently contains the documentation and planning materials for the adapter design. Firmware implementation may be developed in `src/` once the HID report mappings and USB peripheral behavior are finalized.

## Notes

- Fanatec RJ12 ports require specific digital and analog behaviors that differ from generic USB devices.
- The handbrake path must provide a stable analog output and preserve the minimum rest voltage expected by the wheel base.
- The shifter path should avoid driving the Fanatec pin high; it is safer to pulse each pin low and then release it to float high via the wheel base pull-ups.

---

For detailed design and wiring information, see the documents in `docs/`.
