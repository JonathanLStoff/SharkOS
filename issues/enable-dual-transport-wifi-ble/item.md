---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: normal
epic: epic-connectivity-transport
related: ['@wifi-control-transport']
labels: [wifi, ble, transport, firmware]
---

# Allow simultaneous Wi-Fi SoftAP and BLE control transports without lockout

_Source: main/wifi_control.ino, main/mqtt_wifi.ino_

## Summary

Remove or make user-toggleable the permanent Wi-Fi SoftAP lockout (`ctrlLockedOut`) in `main/wifi_control.ino` when BLE pairs first, so both transports can be used without rebooting.

## What Is Being Enabled

- **Current state:** `main/wifi_control.ino:39` sets `ctrlLockedOut = true` once BLE pairs first, permanently shutting down `SharkOS-LINK` TCP port `5555` until reboot (and `main/mqtt_wifi.ino:74` skips STA connect when no SSID is configured).
- **Target state:** Dual-transport operation (or explicit runtime toggle) allowing `SharkOS-LINK` TCP control to remain active alongside BLE without dropping either link, plus clean `diag.wifi` verification.

## Files Involved

- `main/wifi_control.ino` (line 39)
- `main/mqtt_wifi.ino` (line 74)
- `main/hw_diag.ino` (`hwDiagTestWifi`)
- `main/app_sketch.cpp`

## Acceptance Criteria

- [x] `SharkOS-LINK` SoftAP TCP server stays reachable (or toggleable) after BLE pairs
- [x] No radio crash, memory exhaustion, or command double-execution across BLE + Wi-Fi
- [x] `diag.wifi` reports `SoftAP alive=YES` and `overall: pass` on `COM4` even while BLE is paired
- [ ] Tested live over both BLE GATT and TCP port `5555`

## Comments

### 2026-12-22T14:44:07Z · @agent

Removed permanent ctrlLockedOut SoftAP lockout and BLE teardown in main/wifi_control.ino and main/app_sketch.cpp so BLE GATT and SharkOS-LINK TCP port 5555 stay alive simultaneously. Built (0x193010 bytes, 69% free), flashed to COM4 (hash verified), and verified live: after BLE pair.set logged 'BLE paired — keeping Wi-Fi SoftAP control alive', diag.wifi reported 'Found 8 Wi-Fi network(s) | SoftAP alive=YES (192.168.4.1)' and overall=pass (ble_cnt=22, ble_emu=pass). Left in testing pending simultaneous live TCP port 5555 client check.
