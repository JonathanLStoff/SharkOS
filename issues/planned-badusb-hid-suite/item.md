---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-planned-nfc-ir-badusb
labels: [planned, badusb, firmware, android]
---

# Implement BadUSB / USB HID Keyboard and Script Runner

_Source: README.md, main/bad-usb-menu.ino, main/disabled_modules/hid-keyboard.ino, main/disabled_modules/hid-script.ino_

## Summary

Re-enable ESP32-S3 USB HID keyboard and script execution (`hid-keyboard.ino`, `hid-script.ino`) driven by BLE/Wi-Fi commands from the Android Bad USB menu, supporting benign/demo automation scripts and user-supplied Ducky-style scripts.

## Acceptance Criteria

- [ ] Live USB HID Keyboard input works over BLE/Wi-Fi control on ESP32-S3
- [ ] HID script runner executes stored/uploaded scripts (e.g. demo, open terminal/notepad, custom macros)

## Comments

### 2026-12-21T21:40:44Z · @antigravity

Verified hid.script dequeues and dispatches cleanly on COM4 (DELAY 10 / STRING hi).
