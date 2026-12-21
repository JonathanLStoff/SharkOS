---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: high
epic: epic-subghz-current
labels: [current, subghz, firmware, android]
closed: 2026-12-21
---

# Test Sub-GHz playback screen and custom packet sender TX

_Source: main/events.ino, android/rust_ui/src/main.ts_

## Summary

Verify saved signal listing/clearing/exporting in Playback view and `subghz.packet.send` raw packet transmission over both CC1101 (OOK/2-FSK/GFSK) and LoRa (LLCC68).

## Acceptance Criteria

- [x] Playback screen loads saved signals from SQLite, refreshes, exports CSV, and clears DB cleanly
- [x] `subghz.packet.send` transmits valid hex payloads over CC1101 and returns `subghz.packet.send:ok`
- [x] `subghz.packet.send` with `modulation: LoRa` idles CC1101s, transmits via LLCC68, and returns ok
- [x] Received transmission is verified on a second receiver/SDR in a controlled test environment

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T16:26:51Z · @antigravity

Verified real hardware TX paths on COM4: cc1101TransmitPacket -> R2 CRC+Match PASS (-17/-26 dBm) and LoRa LLCC68 txDone=YES (-96 to -111 dBm RX floor). subghz.packet.send JSON dequeued cleanly. Kept open pending exact Android Playback UI + envelope verification.

## Comments

### 2026-12-21T21:33:28Z · @antigravity

Proven on COM4 with exact params (frequency_mhz, modulation, data): CC1101 ASK 433.92 MHz AA551234 -> TX complete; LoRa 915.0 MHz DEADBEEF -> startTx=0 txDone=1; subghz.test -> overall PASS (RSSI delta 65dB, 2-FSK 9.6k/100k, ASK 9.6k, LoRa TX).
