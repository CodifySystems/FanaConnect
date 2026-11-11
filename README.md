# FanaConnect

A USB-to-Fanatec adapter. It reads a USB handbrake and a USB sequential
shifter as a USB host and reproduces the signals of genuine Fanatec
peripherals on the wheel base's RJ12 ports, so titles and consoles that only
accept Fanatec hardware see them as native devices.

Supported today: Conspit H3 hydraulic handbrake, Sim-Lab push-pull shifter.

## Status

| Area | State |
|---|---|
| USB device discovery | done |
| Measurement of genuine Fanatec handbrake, shifters and base inputs | done |
| Firmware | written; not yet run against a wheel base |
| Rev A circuit (Nano + MAX3421E module) | design final; output stages not yet bench-validated |
| Rev B custom PCB | specification written; not ordered |

What is left: [`docs/Remaining_Tasks.md`](docs/Remaining_Tasks.md).

## Documents

| Document | Contents |
|---|---|
| [`docs/Design.md`](docs/Design.md) | pinouts, circuit, wiring diagram, bill of materials, firmware settings |
| [`docs/Build_Guide.md`](docs/Build_Guide.md) | step-by-step build and bring-up of the Rev A prototype |
| [`docs/Remaining_Tasks.md`](docs/Remaining_Tasks.md) | open work, in order |
| [`docs/analysis/FanaConnect_Verified_Findings.md`](docs/analysis/FanaConnect_Verified_Findings.md) | measurements on genuine hardware — the source of truth for every Fanatec figure |
| [`docs/pcb/FanaConnect_PCB_Spec.md`](docs/pcb/FanaConnect_PCB_Spec.md) | Rev B custom board specification (for Diode Computers) |
| [`src/discovery/`](src/discovery/) | USB HID discovery sketch, guide and captured device profiles |
| [`src/firmware/FanaConnect_Firmware/`](src/firmware/FanaConnect_Firmware/) | the HID-to-Fanatec bridge firmware |

## How it works

- **Handbrake:** the 12-bit USB axis sets a 62.5 kHz PWM duty on D3; a
  10 kΩ + 100 nF filter and a unity-gain buffer turn it into the 1.4–4.15 V
  signal a genuine handbrake produces.
- **Shifter:** each pull of the lever pulls the upshift or downshift line to
  ground once, like the genuine shifter's switch. The lines are never driven
  high.
- **USB:** a MAX3421E host controller and the USB Host Shield Library 2.0.

## A note on sources

Early drafts of this project's documentation contained invented Fanatec
specifications. Every Fanatec figure now in the repo is marked as measured,
derived, from a datasheet, or unverified; anything unverified is listed in the
remaining tasks instead of being assumed.
