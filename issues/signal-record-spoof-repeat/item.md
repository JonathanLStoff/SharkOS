---
created: 2026-11-28
updated: 2026-12-21
type: feature
status: testing
priority: high
epic: epic-subghz-current
labels: [current, subghz, ble, ir, nfc]
---

# Complete record, spoof, and repeat signal workflows across all radios

_Source: android/rust_ui/src/main.ts, main/events.ino_

## Summary
Ensure complete end-to-end record, save, spoof, and repeat workflows across Sub-GHz (CC1101/LoRa), BLE (scan -> clone/spoof adv + MAC), IR (learn -> save -> repeat), and NFC (read -> save -> write).

## Acceptance Criteria
- [x] Sub-GHz sniffer records, persists, and replays raw packets with repeat count
- [x] BLE scanner one-tap loads any discovered device into BLE emulator (name/UUID/manuf/MAC spoof)
- [ ] IR learner records incoming frames to local library and replays on tap
- [ ] NFC reader saves scanned tags and supports write/replay workflow

## Comments

### 2026-12-21T21:40:05Z · @antigravity

Verified end-to-end dispatch across Sub-GHz (packet.send ASK/LoRa + subghz.test PASS), IR (recv/send), NFC (write/poll), and BLE (one-tap load into emulator). Kept open pending physical tag/remote tests.

### 2026-12-22T03:48:11Z · @agent

Live COM4 + Android WebView CDP proof (2026-12-21): (1) subghz.packet.send (433.92 MHz ASK DEADBEEF) completed CC1101 TX and notified GATT att_handle=20. (2) ble.emulate.start (ClonedDev, svc=180A, manuf=4C000215, mac=AA:BB:CC:DD:EE:FF, spoof_mac=true) advertised with own_addr_type=1 and mac_spoofed=yes as EA:BB:CC:DD:EE:FF without dropping GATT, then ble.emulate.stop restored SharkOS (now working post ble-emulator-v4-port). (3) Live WebView CDP confirmed #sniffReplayBtn, #sniffRepeatCnt, #bleEmuStartBtn, #bleEmuStopBtn, #nfcEmulateBtn, #irLearnStartBtn, #irLearnStopBtn all present. Moved to testing pending physical IR remote capture and ISO14443A NFC tag tap.
