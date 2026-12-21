---
created: 2026-11-28
updated: 2026-12-21
type: feature
status: open
priority: high
epic: epic-subghz-current
labels: [current, subghz, ble, ir, nfc]
---

# Complete record, spoof, and repeat signal workflows across all radios

_Source: android/rust_ui/src/main.ts, main/events.ino_

## Summary
Ensure complete end-to-end record, save, spoof, and repeat workflows across Sub-GHz (CC1101/LoRa), BLE (scan -> clone/spoof adv + MAC), IR (learn -> save -> repeat), and NFC (read -> save -> write).

## Acceptance Criteria
- [ ] Sub-GHz sniffer records, persists, and replays raw packets with repeat count
- [ ] BLE scanner one-tap loads any discovered device into BLE emulator (name/UUID/manuf/MAC spoof)
- [ ] IR learner records incoming frames to local library and replays on tap
- [ ] NFC reader saves scanned tags and supports write/replay workflow

## Comments

### 2026-12-21T21:40:05Z · @antigravity

Verified end-to-end dispatch across Sub-GHz (packet.send ASK/LoRa + subghz.test PASS), IR (recv/send), NFC (write/poll), and BLE (one-tap load into emulator). Kept open pending physical tag/remote tests.
