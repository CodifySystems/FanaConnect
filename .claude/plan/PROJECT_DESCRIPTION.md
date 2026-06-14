# Project Description

## Fanatec USB HID Adapter

### Decription

Design, and plan to build an interface adapter to connect multiple 3rd party USB HID devices and game controllers to a Fanatec wheel base via the RJ-12 expansion ports. 

### Notes

The expansion ports on the Fanatec wheel base are:
Shifter 1
Shifter 2
Handbrake

The hardware interface adapter will be built with an Arduino Nano v3 ATmega328P with a micro USB host shield  using the USB Host Shield 2.0 library.

Most sim racing peripherals act as a USB HID slave device, usually identifying as a Game Input Controller. The software should be built to easily identify and configure connected controllers and allow the button l and x-axis output mappings to the RJ12 port on the wheelbase according to the documentation of those pinouts for the analog and digital signals necessary for the wheel base to correctly identify.

### References

The Fanatec pinout documentation is available here: https://github.com/FendtXerion3800/Fanatec-Pinout/wiki/3.-Shifters