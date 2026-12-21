---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, wifi]
---

# Support Wi-Fi RTT / Fine Timing (802.11mc / 802.11az) (UL + DL)

## Description

## Target Standard

- **Category:** Wi-Fi / WLAN
- **Signal / Standard:** Wi-Fi RTT / Fine Timing (802.11mc / 802.11az)
- **Frequency Range:** 2.4 / 5 / 6 GHz
- **Special Hardware Required:** Picosecond-resolution timestamping clock inside Wi-Fi PHY/MAC

## Current SharkOS Gap (UL / DL)

No UL or DL FTM/RTT ranging implementation across 2.4/5/6 GHz.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Wi-Fi RTT / Fine Timing (802.11mc / 802.11az)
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
