---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, mesh]
---

# Support Thread / Matter / Zigbee (IEEE 802.15.4) (UL + DL)

## Description

## Target Standard

- **Category:** Smart Home / Mesh
- **Signal / Standard:** Thread / Matter / Zigbee (IEEE 802.15.4)
- **Frequency Range:** 2400–2483.5 MHz
- **Special Hardware Required:** 802.15.4 radio transceiver (typically integrated into Wi-Fi/BT combo silicon)

## Current SharkOS Gap (UL / DL)

No UL or DL. ESP32-S3 lacks native 802.15.4 PHY (needs ESP32-C6/H2 or external 802.15.4 radio).

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Thread / Matter / Zigbee (IEEE 802.15.4)
- [ ] Downlink (RX/DL) verified on real hardware
- [ ] Uplink (TX/UL) verified on real hardware (or marked N/A if receive-only standard)
- [ ] Control commands synced between firmware and Android UI

## Signal Direction & Duplexing Matrix (Table 1: 5 types × TX/RX)

- [ ] DL + TX (Downlink transmit)
- [ ] DL + RX (Downlink receive)
- [ ] UL + TX (Uplink transmit)
- [ ] UL + RX (Uplink receive)
- [ ] Sidelink + TX (Device-to-device transmit)
- [ ] Sidelink + RX (Device-to-device receive)
- [ ] FDD + TX (Freq. division duplex transmit)
- [ ] FDD + RX (Freq. division duplex receive)
- [ ] TDD + TX (Time division duplex transmit)
- [ ] TDD + RX (Time division duplex receive)
