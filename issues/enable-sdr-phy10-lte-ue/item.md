---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-component-port']
labels: [sdr, lte, firmware]
---

# Re-integrate excluded NoModem phy10 and lte_ue components

_Source: main/CMakeLists.txt, external/NoModem/_

## Summary

Re-integrate the excluded `phy10` and `lte_ue` components from `external/NoModem` into `main/CMakeLists.txt` (previously omitted during `sdr-component-port` to save build size during initial scanning bring-up).

## What Is Being Enabled

- **Current state:** `sdr-component-port` only wired `esp_sdr`, `sdr_os`, `lte_phy`, `board_xtal`, and `cell_scan` sources into `main/CMakeLists.txt`, excluding `phy10` and `lte_ue`.
- **Target state:** `phy10` and `lte_ue` compiled and linked into the SharkOS firmware cleanly without breaking the existing 5 MB app partition budget or PSRAM/DIRAM limits.

## Files Involved

- `main/CMakeLists.txt`
- `external/NoModem/components/phy10`
- `external/NoModem/components/lte_ue`
- `sdkconfig.defaults`

## Acceptance Criteria

- [x] `phy10` and `lte_ue` added to `main/CMakeLists.txt` and linked with zero errors
- [x] Image fits comfortably inside the 5 MB `factory` app partition with healthy free DIRAM
- [x] Flashed to `COM4` and `diag.run` reports `overall: pass`
- [ ] `cell.selftest` / `cell.scan.status` continue to work without regression
