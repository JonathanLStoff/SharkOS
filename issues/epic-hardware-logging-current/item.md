---
created: 2026-11-27
updated: 2026-12-20
type: epic
status: open
priority: normal
labels: [current, nfc, ir, gpio, logging, algorithms, firmware, android]
---

# Current: NFC, IR, Oscilloscope, Sensors & External Logging

## Summary

Tracks testing of currently implemented auxiliary hardware tools (PN532 NFC polling, ADC oscilloscope stream, basic IR TX/RX hooks, Android sensors/cell scan), RF analysis & cipher helpers, and external PostgreSQL/MQTT logging pipelines.

## Acceptance Criteria

- [ ] PN532 NFC passive tag polling reports UID to Android UI
- [ ] Oscilloscope ADC stream and basic IR hooks verified
- [ ] PostgreSQL table auto-creation and MQTT real-time publishing + ESP32 Wi-Fi/MQTT config verified
- [ ] RF analysis algorithms and working decryption helpers verified from UI
- [ ] Android local sensor listener and cell scan verified on device

## Tests Run

_Pending hardware + app verification._
