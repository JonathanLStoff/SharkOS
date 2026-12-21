---
created: 2026-11-27
updated: 2026-12-20
type: epic
status: open
priority: high
labels: [current, subghz, firmware, android]
---

# Current: Sub-GHz Radio Suite (CC1101 & LoRa)

## Summary

Tracks end-to-end hardware and UI testing for all currently implemented Sub-GHz features: dual-CC1101 & LoRa spectrum analyzer, packet sniffer + SQLite session storage, playback & packet sender, disruptor/smart-disruptor controls, and dual-CC1101 loopback self-test.

## Acceptance Criteria

- [ ] Spectrum analyzer works for CC1101 (dual modulation) and LoRa ranges
- [ ] Packet sniffer captures, filters, inspects (Hex/Binary/Text), saves to SQLite, and exports CSV
- [ ] Playback & custom packet TX succeed on CC1101 and LoRa
- [ ] Disruptor / Smart Disruptor config, status feedback, and stop-idle behavior verified
- [ ] CC1101 loopback self-test (`subghz.test`) passes and renders pass/fail UI

## Tests Run

_Pending hardware + app verification._
