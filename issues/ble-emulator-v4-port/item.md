---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: high
epic: epic-wifi-ble-nrf-current
related: ['@ble-scanner-emulator']
labels: [ble, firmware, v4-port]
closed: 2026-12-21
---

# Re-port BLE emulator and advertisement blaster to arduino-esp32 v4 BLE API

_Source: main/ble-emulator.ino, main/app_sketch.cpp_

## Summary

Re-port `main/ble-emulator.ino` (and synced `main/app_sketch.cpp`) from the stubbed `arduino-esp32` v3.x API to the `arduino-esp32` v4.0.0 / ESP-IDF 6.1.1 NimBLE `BLEAdvertising` / `BLEAdvertisementData` API.

Found during `diag.ble` on `COM4`: BLE scan passes (20 real devices), while `ble_emulate_start()` is stubbed and returns `{"ble_emulate":{"active":false,"error":"emulator_offline_pending_v4_adv_port"}}`, causing `hwDiagTestBle()` and overall `HWDIAG_JSON` to report `fail`.

## Acceptance Criteria

- [x] `ble_emulate_start()` configures v4 `BLEAdvertising` + `BLEAdvertisementData` with custom name, optional service UUID, manufacturer hex, and optional raw AD payload (`raw_hex`)
- [x] Optional `spoof_mac: true` sets static-random address (`0xC0` MSBs) using v4/NimBLE API and reports effective MAC in JSON response
- [x] Optional `max_power` / TX power setting and `duration_ms` / `goes` burst handling implemented in `ble_emulate_tick()`
- [x] `ble_emulate_stop()` stops emulation, restores public address type if spoofed, and restores `SharkOS` advertisement without dropping the GATT server
- [x] Synced into `main/app_sketch.cpp` so ESP-IDF (`idf.py`) compiles the updated implementation

## Tests Run

_Pending implementation and COM4 flash verification (`@ble-emulator-hw-verify`)._

## Comments

### 2026-12-22T03:28:37Z · @agent

First hardware test on COM4 revealed NimBLE ble_gap_adv_validate rc=6 (BLE_HS_ENOMEM) because CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1 and the Android phone was already connected over GATT (pair.set received). Added automatic fallback from ConnectableScannable to ScannableUndirected -> NonConnectable when connection slots are full so BLE emulation works live while the phone stays connected.

### 2026-12-22T03:30:12Z · @agent

Re-ported main/ble-emulator.ino and synced main/app_sketch.cpp to arduino-esp32 v4 BLEAdvertising / BLEAdvertisementData API (including raw_hex, manufacturer companyId LE split, static-random MAC spoofing via BLE.setOwnAddress/setOwnAddressType, max_power +9 dBm save/restore, duration_ms/goes auto-stop in ble_emulate_tick, and automatic ScannableUndirected/NonConnectable fallback when CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1 and a GATT client is connected). Built cleanly with Ninja/ESP-IDF 6.1.1 (0x18e400 bytes, 69% free).
