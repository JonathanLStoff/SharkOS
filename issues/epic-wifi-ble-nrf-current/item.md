---
created: 2026-11-27
updated: 2026-12-20
type: epic
status: open
priority: high
labels: [current, wifi, ble, nrf, firmware, android]
---

# Current: Wi-Fi, BLE & 2.4 GHz (nRF24) Tools

## Summary

Tracks testing of all currently implemented 2.4 GHz wireless tools: Wi-Fi network & channel scanning, Wi-Fi sniffer & promiscuous Wireshark-style frame capture, BLE scanning & BLE device emulation/MAC spoofing, and nRF24 channel occupancy scanning.

## Acceptance Criteria

- [ ] Wi-Fi network scan and channel analyzer populate live UI results
- [ ] Wi-Fi promiscuous frame capture streams MGMT/CTRL/DATA frames and cleanly restores managed Wi-Fi on stop
- [ ] BLE scanner and BLE emulator (name/UUID/manuf/MAC spoof + clean stop) verified
- [ ] nRF24 channel scanner sweeps channels 0-125 without SPI lockups

## Tests Run

_Pending hardware + app verification._
