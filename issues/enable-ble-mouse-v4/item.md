---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: open
priority: normal
epic: epic-planned-wifi-ble-tools
related: ['@planned-ble-hid-gatt']
labels: [ble, hid, v4-port, firmware]
---

# Re-port BLE HID Mouse (ble-mouse.ino) to arduino-esp32 v4 API

_Source: main/disabled_modules/ble-mouse.ino, main/disabled_modules/BleMouse.h_

## Summary

Re-port `main/disabled_modules/ble-mouse.ino` and `BleMouse.h` to the `arduino-esp32` v4.0.0 `BLEHIDDevice` API so BLE HID mouse emulation works cleanly alongside the SharkOS GATT server.

## What Is Being Enabled

- **Current state:** `ble-mouse.ino` and `BleMouse.h` are parked in `main/disabled_modules/` and target the old v3.x BLE API.
- **Target state:** Ported to `managed_components/espressif__arduino-esp32/libraries/BLE/src/hid/BLEHIDDevice.h`, callable via SharkOS command dispatch without dropping or corrupting the primary GATT transport.

## Files Involved

- `main/disabled_modules/ble-mouse.ino`
- `main/disabled_modules/BleMouse.h`
- `main/events.ino` / `main/app_sketch.cpp`

## Acceptance Criteria

- [ ] `ble-mouse.ino` / `BleMouse.h` ported to v4 `BLEHIDDevice` API
- [ ] Compiles cleanly into `app_sketch.cpp` with ESP-IDF 6.1.1
- [ ] Mouse move/click actions verified live against a paired host without breaking SharkOS GATT
- [ ] Boot diag (`diag.run`) passes on `COM4`
