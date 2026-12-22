---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: low
epic: epic-wifi-ble-nrf-current
labels: [nrf24, firmware]
---

# Re-enable optional second nRF24 radio (nrf2Tx) path

_Source: main/hardware-utils.ino, main/app_sketch.cpp_

## Summary

Re-enable the second nRF24 radio (`nrf2Tx` / radio2) code paths commented out in `main/hardware-utils.ino` and verify pin/SPI bus coexistence.

## What Is Being Enabled

- **Current state:** `main/hardware-utils.ino:353`, `649`, and `840` comment out `nrf2Tx`, second nRF24 module initialization (`CSN2`/`CE2` unassigned), and `deactivateNRF2()`.
- **Target state:** Configurable `NRF2_CSN` / `NRF2_CE` pin defines (without colliding with CC1101, PN532, LoRa, USB `19/20`, PSRAM `33-37`, or strapping pins), clean probe/fallback when hardware is absent, and active TX/deinit helpers when populated.

## Files Involved

- `main/hardware-utils.ino` (lines 353, 649, 840)
- `main/app_sketch.cpp`
- `main/globals.h`

## Acceptance Criteria

- [x] Safe non-conflicting `NRF2_CSN` / `NRF2_CE` pin mapping documented and wired
- [x] `nrf2Tx` and `deactivateNRF2()` re-enabled behind runtime presence probe (no hang if absent)
- [x] Shared SPI bus peer `VERSION` checks (`CC1101 #1/#2 = 0x14`) pass after probe
- [x] Built, flashed to `COM4`, and verified live via `diag.nrf24` / `diag.run`
