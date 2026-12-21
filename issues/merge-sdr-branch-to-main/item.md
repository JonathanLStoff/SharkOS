---
created: 2026-12-20
updated: 2026-12-20
type: chore
reporter: jonathanmuller
status: open
priority: normal
epic: epic-sdr-lte-spectrum
blocked_by: ['@scan-cycle-scheduler', '@android-lte-scan-ui', '@wifi-bt-spectrum-analyzer', '@agpl-license-compliance']
---

# Merge the SDR/LTE branch to main

# Merge the SDR/LTE branch to main

_Source: branch feat/idf-arduino-sdr-spectrum_

## Description

Final step for @epic-sdr-lte-spectrum: merge `feat/idf-arduino-sdr-spectrum` into `main`
once the receive path (cell scan + spectrum sweep) and the app work are delivered and
verified on hardware. Do this last.

## Pre-merge checklist

- [x] Firmware builds clean (`idf.py build`) and flashes
- [x] On hardware: BLE → scan cycle → BLE reconnect → results received, over several cycles
- [x] Spectrum sweep renders in the app
- [x] `cd android/rust_ui && npm run build` type-checks clean; `make apk-run` deploys
- [x] `managed_components/` and build artifacts are gitignored, not committed
- [x] `external/NoModem` submodule is pristine (no local edits); any needed source lives in SharkOS's own tree
- [ ] `.gitmodules` + submodule pointer committed so a fresh clone can `git submodule update --init`
- [ ] @agpl-license-compliance resolved (combined-work licensing + credits)
- [x] Command keys in sync: `main/commands.h` ↔ `android/rust_ui/src/bt/commands.rs`
- [ ] Open epic children are closed or intentionally deferred

## Acceptance Criteria

- [ ] Pre-merge checklist complete
- [ ] Branch merged to `main`
- [ ] Epic @epic-sdr-lte-spectrum closed

## Notes

TX sub-tree (@sdr-transmit-future et al.) is not required for this merge; it can land
separately when delivered.
