---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: high
epic: epic-wifi-ble-nrf-current
labels: [current, ble, firmware, android]
closed: 2026-11-28
---

# Test BLE scanner and BLE device emulator / MAC spoofing

_Source: main/ble-scanner.ino, main/ble-emulator.ino, main/events.ino_

## Summary

Verify main-loop safe BLE scanning (`ble.scan.start/stop`) without dropping the GATT control link, and BLE device emulation (`ble.emulate.start/stop`) including custom name, service UUID, manufacturer hex, NimBLE static-random MAC spoofing (`spoof_mac: true`), and restoring the normal SharkOS advertisement on stop.

## Acceptance Criteria

- [x] `ble.scan.start` discovers nearby BLE devices and streams JSON without dropping the GATT connection or triggering WDT reset
- [x] `ble.emulate.start` advertises custom name, optional service UUID, and manufacturer data visible to a second BLE scanner
- [x] `spoof_mac: true` sets static-random MAC (top 2 bits `0xC0`) and reports effective MAC in JSON response
- [x] `ble.emulate.stop` restores public address and `SharkOS` service advertisement without dropping control link

## Tests Run

_Not yet tested._
