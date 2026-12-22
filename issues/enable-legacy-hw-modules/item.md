---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: low
epic: epic-planned-gpio-hardware-tools
labels: [firmware, i2c, ir, adc]
---

# Restore and test remaining disabled_modules utilities (oscilloscope, i2c, IR, data-usage, settings)

_Source: main/disabled_modules/_

## Summary

Audit, restore, and test the remaining non-deadcode modules in `main/disabled_modules/`: `oscilloscope.ino`, `i2c-scanner.ino`, `INFRARED-READ-SAVED.ino`, `data-usage.ino`, and `setteings-menu.ino`.

## What Is Being Enabled

- **Current state:** These 5 modules sit under `main/disabled_modules/` and are excluded from the active build; some functionality is partially covered in `events.ino`, while saved IR reads, legacy oscilloscope helpers, I2C helpers, and data-usage tracking remain disabled.
- **Target state:** Each module is either cleanly ported into `main/` (and synced into `app_sketch.cpp`) with no duplicate symbols, or explicitly merged into the active handler covering its exact behavior, then verified live on `COM4`.

## Files Involved

- `main/disabled_modules/oscilloscope.ino`
- `main/disabled_modules/i2c-scanner.ino`
- `main/disabled_modules/INFRARED-READ-SAVED.ino`
- `main/disabled_modules/data-usage.ino`
- `main/disabled_modules/setteings-menu.ino`
- `main/app_sketch.cpp`

## Acceptance Criteria

- [ ] Every function across all 5 modules restored or merged into active `main/` handlers
- [x] No duplicate symbols, WDT hangs, or SPI/I2C bus conflicts
- [x] Firmware builds and flashes cleanly to `COM4`
- [x] `diag.adc`, `i2c.scan.once`, `ir.recv.start/stop`, and `device.status` verified live on `COM4`
