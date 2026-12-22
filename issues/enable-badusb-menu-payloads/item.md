---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: open
priority: low
epic: epic-planned-nfc-ir-badusb
related: ['@enable-usb-hid-badusb']
labels: [badusb, hid, firmware]
---

# Restore commented-out BadUSB menu entries and handlers in bad-usb-menu.ino

_Source: main/bad-usb-menu.ino_

## Summary

Restore the commented-out BadUSB menu entries and execution cases in `main/bad-usb-menu.ino` alongside `enable-usb-hid-badusb`.

## What Is Being Enabled

- **Current state:** `main/bad-usb-menu.ino` has commented-out menu entries and switch cases (e.g., lines 40, 165–352) because `USBHIDKeyboard.h` and `USB.begin()` were disabled.
- **Target state:** BadUSB menu entries and script execution cases restored and routed through the enabled USB HID keyboard driver (`@enable-usb-hid-badusb`).

## Files Involved

- `main/bad-usb-menu.ino`
- `main/app_sketch.cpp`

## Acceptance Criteria

- [ ] Commented-out menu entries restored cleanly without compile errors
- [ ] Script dispatch works alongside USB CDC serial on ESP32-S3
- [ ] Built, flashed to `COM4`, and verified live
