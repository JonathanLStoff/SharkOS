---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: normal
epic: epic-subghz-current
labels: [subghz, lora, firmware]
---

# Wire not_implemented and empty handlers in sub-ghz-menu.ino

_Source: main/sub-ghz-menu.ino:29-55_

## Summary

Replace the `not_implemented` responses, placeholder `READ RAW` call, and empty switch cases (5–8) in `main/sub-ghz-menu.ino:29-55` with real Sub-GHz handlers.

## What Is Being Enabled

- **Current state:**
  - Case 1 (`READ RAW`): calls `cc1101Read()` with `// READ RAW (placeholder)`
  - Case 2: emits `notifyStatus("frequency.analyzer:not_implemented")`
  - Case 4: emits `notifyStatus("subghz.saved:not_implemented")`
  - Cases 5–8 (`CC1101 READ`, `CC1101 JAM`, `LORA READ`, `LORA JAM`): empty no-op `break;` statements
- **Target state:** Every menu entry routes to its real firmware implementation (`cc1101Read`, analyzer, saved playback, `cc1101Jam`, `loraRead`, `loraJam`).

## Files Involved

- `main/sub-ghz-menu.ino` (lines 29–55)
- `main/app_sketch.cpp`

## Acceptance Criteria

- [x] `frequency.analyzer:not_implemented` and `subghz.saved:not_implemented` replaced with real handlers
- [x] Cases 5–8 wired to their real CC1101 / LoRa read and TX/disrupt functions
- [x] Firmware builds and flashes cleanly to `COM4`
- [x] Verified with `diag.cc1101` / `diag.lora`
