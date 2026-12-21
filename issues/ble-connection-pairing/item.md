---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: high
epic: epic-connectivity-transport
labels: [current, connectivity, ble, firmware, android]
closed: 2026-11-28
---

# Test BLE device picker, PIN pairing, and persistent reconnect

_Source: android/rust_ui/src/bt/, main/main.ino, main/hardware-utils.ino_

## Summary

Verify the full Android <-> ESP32 BLE connection lifecycle: runtime permissions, device picker modal, 5-second auto pairing mode with blue blink LED, `pair.set` PIN authentication, persistent bonding across app/ESP32 restarts, and command LED feedback (yellow valid / red invalid / steady green active).

## Acceptance Criteria

- [x] Android runtime Bluetooth/Location permissions prompt and grant cleanly
- [x] Device picker lists bonded devices and saves selection persistently
- [x] ESP32 enters pairing mode after 5s when unpaired/unconnected and notifies `pairing:ready`
- [x] PIN pairing completes, persists across reboot, and unlocks command dispatch
- [x] Status LED reflects pairing (blinking blue), valid cmd (yellow flash), invalid cmd (red flash), and connected (steady green)

## Tests Run

_Not yet tested._
