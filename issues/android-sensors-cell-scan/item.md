---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-hardware-logging-current
labels: [current, gpio, android, firmware]
closed: 2026-12-21
---

# Test Android local sensor stream, cell scan, and firmware sensor stream

_Source: android/rust_ui/src/lib.rs, main/events.ino_

## Summary

Verify Android JNI `start_sensor_listener` (accelerometer live chart) and `cell_scan_start` (`#cell-scan-output`), plus firmware `sensor.stream.start/stop` placeholder stream.

## Acceptance Criteria

- [x] Android `cell_scan_start` displays cell info in `#cell-scan-output` without crashing or permission errors
- [x] Android `start_sensor_listener` streams accelerometer readings to `#sensorChart`
- [x] Firmware `sensor.stream.start/stop` starts and stops cleanly over BLE/Wi-Fi

## Tests Run

- 2026-12-21 (`ZY22H5JP3S`, `adb`): Tapped **Cell Info** → `#cell-scan-output` rendered real live `NR5G 310-260 CID:6574755851 PCI:190 TAC:8667392 ARFCN:427230 -87 dBm`.
- 2026-12-21 (`ZY22H5JP3S`, `adb`): Tapped **Start Sensors** → `#sensorReadout` updated live (`X:0.0 Y:0.2 Z:9.8`) and `#sensorChart` plotted real accelerometer magnitude (`~9.8 m/s²`).
