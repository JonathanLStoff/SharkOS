---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: in-progress
priority: normal
epic: epic-planned-sd-system-apps
related: ['@planned-sd-file-manager']
labels: [sd, storage, firmware]
---

# Re-enable SD card driver, formatter, info, and OTA flasher

_Source: main/flasher-tool-function.ino, main/disabled_modules/sd-info.ino, main/disabled_modules/sd-formater.ino_

## Summary

Re-enable SD card support (`<SD.h>`) in `main/flasher-tool-function.ino` and restore `sd-info.ino` and `sd-formater.ino` from `main/disabled_modules/` with proper shared-SPI bus coexistence guards.

## What Is Being Enabled

- **Current state:** `main/flasher-tool-function.ino:2` comments out `#include <SD.h>` (`saves ~30KB flash, prevents SPI conflicts`), leaving `flashBinary()` and SD helpers as stubs. `sd-info.ino` and `sd-formater.ino` sit in `main/disabled_modules/`.
- **Target state:** Real SD mount, `sd.info` stats, `sd.format` (explicit user trigger), and `sd.flash` OTA from SD binary, properly deasserting peer CS pins on FSPI/HSPI so CC1101 and PN532 are never corrupted.

## Files Involved

- `main/flasher-tool-function.ino`
- `main/disabled_modules/sd-info.ino`
- `main/disabled_modules/sd-formater.ino`
- `main/app_sketch.cpp`

## Acceptance Criteria

- [ ] `<SD.h>` enabled with dedicated CS pin and peer-CS deassertion guards
- [ ] `sd-info.ino`, `sd-formater.ino`, and `flashBinary()` restored and compiled cleanly
- [ ] Missing SD card fails gracefully without hanging or corrupting CC1101 #1 (`VER=0x14`)
- [ ] Tested live on `COM4` via `sd.info`, `files.list`, and `diag.run`
