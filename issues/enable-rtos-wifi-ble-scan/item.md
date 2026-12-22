---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: open
priority: low
epic: epic-wifi-ble-nrf-current
labels: [wifi, ble, firmware]
---

# Re-enable disabled RTOS-context Wi-Fi/BLE scan paths safely

_Source: main/events.ino:353,361, main/hardware-utils.ino:464_

## Summary

Resolve and re-enable the disabled Wi-Fi/BLE scan blocks in `main/events.ino:353,361` and `main/hardware-utils.ino:464` (plus commented-out simulation in `main/subghz_control.ino:864-883`).

## What Is Being Enabled

- **Current state:**
  - `main/events.ino:353`: `// WiFi scanning DISABLED in RTOS task context.`
  - `main/events.ino:361`: `// BLE scanning DISABLED in RTOS task context.`
  - `main/hardware-utils.ino:464`: `/* BLE SCANNING DISABLED TO PREVENT CRASH/CONNECTION ISSUES ...`
- **Target state:** Clean, crash-free async/main-loop-safe Wi-Fi & BLE scanning invoked from every task context without dropping active GATT connections or leaving dead commented blocks.

## Files Involved

- `main/events.ino` (lines 353, 361)
- `main/hardware-utils.ino` (line 464)
- `main/subghz_control.ino` (lines 864–883)
- `main/app_sketch.cpp`

## Acceptance Criteria

- [ ] RTOS-safe dispatch implemented so Wi-Fi and BLE scans work from every trigger path without crashes
- [ ] Dead commented-out blocks cleaned up once active paths are verified
- [ ] Verified live on `COM4` (`diag.wifi`, `diag.ble`, `diag.run`) with active BLE link
