---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: normal
epic: epic-planned-sd-system-apps
labels: [planned, storage, firmware, android]
closed: 2026-11-28
---

# Implement SD card file browser, formatter, stats, and SD flasher tool

_Source: README.md, main/events.ino, main/disabled_modules/sd-info.ino, main/disabled_modules/sd-formater.ino, main/flasher-tool-function.ino_

## Summary

Implement real SD card management over BLE/Wi-Fi: replace the `files.list:root-not-implemented` stub with directory listing + rename + delete, return structured JSON from `sd.info`, re-enable `sd-formater.ino` with confirmation safeguards, and wire the SD firmware flasher tool.

## Acceptance Criteria

- [x] `files.list` returns structured directory entries (name, size, is_dir) and supports rename/delete
- [x] `sd.info` returns card type, total/used/free bytes JSON to Settings UI
- [x] SD formatter runs with explicit user confirmation
- [x] SD flasher tool supports flashing `.bin` firmware from SD card
