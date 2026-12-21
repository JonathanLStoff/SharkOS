---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: normal
epic: epic-planned-sd-system-apps
labels: [planned, firmware, android]
closed: 2026-11-28
---

# Implement device Settings & Diagnostics (usage, restart, battery, sys devices, about)

_Source: README.md, main/restart-logic.ino, main/check-sys-devices.ino, main/disabled_modules/data-usage.ino_

## Summary

Wire the planned Settings & System Info features from `README.md` into the Android UI and firmware command dispatcher: `show usage` (heap/PSRAM/flash/uptime), remote `restart`, `batt info`, `sd info`, `check sys devices`, and `about` version/hardware screen.

## Acceptance Criteria

- [x] System usage (RAM/PSRAM/Flash/uptime) and `check sys devices` stream to System Info screen
- [x] Remote `restart` command cleanly reboots ESP32 and notifies client
- [x] `About` screen displays firmware version, chip info, and app version
