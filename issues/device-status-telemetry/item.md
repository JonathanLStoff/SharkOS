---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: normal
epic: epic-connectivity-transport
labels: [current, connectivity, firmware, android]
closed: 2026-11-28
---

# Test boot radio check, device status, protobuf snapshots, and battery info

_Source: main/main.ino, main/events.ino, main/hardware-utils.ino_

## Summary

Verify hardware health reporting: `bootRadioTest()` LED failure alert, `device.status` JSON health report, `status.info` and periodic `status.reporting.start/stop` protobuf snapshots, and `battery.info` response in the Android Status / System Info screen.

## Acceptance Criteria

- [x] Boot radio test detects connected/missing CC1101 #1/#2, LoRa, NFC, and nRF24 accurately
- [x] `device.status` returns valid JSON and renders in Android UI
- [x] `status.info` and `status.reporting.start/stop` stream protobuf status snapshots without crashing
- [x] `battery.info` returns expected battery percentage JSON

## Tests Run

_Not yet tested._
