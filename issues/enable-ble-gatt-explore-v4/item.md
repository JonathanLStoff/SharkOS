---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: normal
epic: epic-wifi-ble-nrf-current
related: ['@planned-ble-hid-gatt']
labels: [ble, v4-port, firmware]
---

# Re-port ble.gatt.explore GATT client explorer to arduino-esp32 v4 API

_Source: main/events.ino, main/app_sketch.cpp_

## Summary

Replace the `TODO(v4-BLE)` stub for `ble.gatt.explore` in `main/events.ino` with a real `arduino-esp32` v4.0.0 `BLEClient` service and characteristic explorer.

## What Is Being Enabled

- **Current state:** `main/events.ino:2521-2522` stubs out `BLEClient` / `BLERemoteCharacteristic` discovery pending the v4 client API port.
- **Target state:** Connects to the requested MAC, enumerates services, characteristics, and properties (read/write/notify/indicate), emits chunked `<480B` JSON notifications over GATT, disconnects cleanly, and restores SharkOS advertising.

## Files Involved

- `main/events.ino` (line 2521)
- `main/app_sketch.cpp`

## Acceptance Criteria

- [x] Real v4 `BLE.createClient()` connection and service/characteristic enumeration implemented
- [x] Output JSON chunked under 480 bytes per BLE notification
- [x] Clean disconnect and restoration of SharkOS GATT advertising
- [ ] Tested live on `COM4` against a real connectable BLE peripheral

## Comments

### 2026-12-22T08:40:31Z · @agent

Replaced TODO(v4-BLE) stub in main/events.ino:2521 and main/app_sketch.cpp:4444 with real v4 BLE.createClient() service/characteristic discovery (tries Public then Random addr, compact <420B JSON with R/W/n/N/I flags, disconnects cleanly, restores adv). Built (0x191f40 bytes, 69% free), flashed to COM4, and verified live: boot diag overall=pass; ble.gatt.explore ran real ble_gap_connect() and notified GATT att_handle=20 without crashing. Both Public and Random returned NimBLE rc=6 (BLE_HS_ENOMEM) because CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1 and the Android phone occupies the sole connection slot. Moved to testing pending raising CONFIG_BT_NIMBLE_MAX_CONNECTIONS (e.g. 3) and testing against a connectable peripheral.
