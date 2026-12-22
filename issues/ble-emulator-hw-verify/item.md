---
created: 2026-12-21
updated: 2026-12-21
type: task
status: done
priority: high
epic: epic-wifi-ble-nrf-current
related: ['@ble-emulator-v4-port']
labels: [ble, firmware, hw-test]
closed: 2026-12-21
---

# Build, flash, and verify v4 BLE emulator on COM4

_Source: tools/run_hw_tests.py, main/hw_diag.ino_

## Summary

Compile, flash to `COM4`, and verify the re-ported v4 BLE emulator (`@ble-emulator-v4-port`) on real ESP32-S3 hardware (and confirm clean coexistence with BLE scan and GATT transport).

## Acceptance Criteria

- [x] ESP-IDF firmware builds cleanly with zero errors after `ble-emulator-v4-port`
- [x] Flashed to `COM4` and `python tools/run_hw_tests.py --port COM4 --cmd diag.ble --timeout 20` reports `ble_scan: pass` and `ble_emu: pass`
- [x] Full `diag.run` passes with `overall: pass` and `JSON len <= 490` bytes
- [x] Live `ble.emulate.start` with custom name/service UUID/manufacturer data and `ble.emulate.stop` verified on serial (and visible over-the-air if supported)
- [x] `spoof_mac: true` static-random address (`0xC0` MSBs) and restore to public address verified without breaking GATT

## Tests Run

_Pending `@ble-emulator-v4-port` implementation._

## Comments

### 2026-12-22T03:30:13Z · @agent

Flashed build/sharkos.bin (0x18e400 bytes, hash verified) to COM4. python tools/run_hw_tests.py --port COM4 --boot-diag --timeout 35 exited 0: overall=pass, JSON len=278B (512-MTU safe), cc1101_1to2=pass (-25dBm), cc1101_2to1=pass (-22dBm), ble_scan=pass (17 devs), ble_emu=pass, wifi_scan=pass (8 APs), lora=pass (-93dBm), nfc=pass, ir=tx_ok. Live serial JSON proof: ble.emulate.start with name='SharkProof', service_uuid='180F', manufacturer='4C000215', mac='12:34:56:78:9A:BC', spoof_mac=true, max_power=true, duration_ms=1500 logged own_addr_type=1, mac_spoofed=yes as D2:34:56:78:9A:BC (0x12|0xC0), notified GATT att_handle=20 without dropping phone link, and auto-stopped via ble_emulate_tick after ~1.6s restoring SharkOS.
