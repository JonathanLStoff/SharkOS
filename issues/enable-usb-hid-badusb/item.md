---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: open
priority: normal
epic: epic-planned-nfc-ir-badusb
related: ['@planned-badusb-hid-suite']
labels: [badusb, hid, firmware]
---

# Re-enable USB HID / BadUSB keyboard and script runner

_Source: main/disabled_modules/hid-keyboard.ino, main/disabled_modules/hid-script.ino, main/hardware-utils.ino_

## Summary

Re-enable USB HID / BadUSB support by restoring `USBHIDKeyboard.h`, `hid-keyboard.ino`, and `hid-script.ino` from `main/disabled_modules/` and enabling `USB.begin()` in `main/hardware-utils.ino`.

## What Is Being Enabled

- **Current state:** `main/hardware-utils.ino:10` comments out `#include "USBHIDKeyboard.h"`, line `924` comments out `USB.begin()`, and `hid-keyboard.ino`, `hid-script.ino`, and `USBHIDKeyboard.h` sit in `main/disabled_modules/`.
- **Target state:** USB HID keyboard and DuckyScript runner (`hid.script`) compiled and operational while preserving USB-Serial/JTAG CDC flashing/logging on ESP32-S3.

## Files Involved

- `main/disabled_modules/USBHIDKeyboard.h`
- `main/disabled_modules/hid-keyboard.ino`
- `main/disabled_modules/hid-script.ino`
- `main/hardware-utils.ino` (lines 10, 924)
- `main/app_sketch.cpp`

## Acceptance Criteria

- [ ] USB HID modules restored and adapted for ESP-IDF 6.1.1 / `arduino-esp32` v4.0.0
- [ ] `USB.begin()` coexists cleanly with USB CDC serial logging/flashing
- [ ] `hid.script` executes a sample keystroke sequence cleanly
- [ ] Built, flashed to `COM4`, and verified live with `diag.run`
