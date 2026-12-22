---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: open
priority: normal
epic: epic-wifi-ble-nrf-current
labels: [ble, flipper, v4-port, firmware]
---

# Re-port Flipper Zero BLE client bridge to arduino-esp32 v4 API

_Source: main/flipper_ble.ino, main/app_sketch.cpp_

## Summary

Re-port `main/flipper_ble.ino` from the stubbed `arduino-esp32` v3.x `BLEClient` API to the `arduino-esp32` v4.0.0 / ESP-IDF 6.1.1 NimBLE client API so `flipper.connect` and `flipper.disconnect` work live.

## What Is Being Enabled

- **Current state:** `main/flipper_ble.ino` is stubbed to no-ops (`TODO(v4-BLE)`) during the ESP-IDF 6.1.1 merge.
- **Target state:** Full v4 `BLE.createClient()` handle implementation with `onConnect`/`onDisconnect` lambdas, service/characteristic discovery for the Flipper Zero SharkFAP service, command forwarding, and clean disconnect without dropping the Android phone GATT server.

## Files Involved

- `main/flipper_ble.ino`
- `main/app_sketch.cpp` (line 5412)
- `main/events.ino` (`CMD_FLIPPER_CONNECT`, `CMD_FLIPPER_DISCONNECT`)

## Acceptance Criteria

- [ ] `flipper_ble.ino` ported to v4 `BLEClient` / `BLERemoteService` / `BLERemoteCharacteristic` API
- [ ] Synced into `main/app_sketch.cpp`
- [ ] Firmware compiles and flashes cleanly to `COM4`
- [ ] `flipper.connect` / `flipper.disconnect` verified live without crashing or breaking BLE GATT
