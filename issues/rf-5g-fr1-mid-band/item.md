---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, 5g]
---

# Support 5G FR1 Mid-Band (n2, n25, n41, n66) (UL + DL)

## Description

## Target Standard

- **Category:** 5G NR Cellular
- **Signal / Standard:** 5G FR1 Mid-Band (n2, n25, n41, n66)
- **Frequency Range:** 1710–2690 MHz
- **Special Hardware Required:** Power Class 2 (26 dBm) HPUE PA, SRS antenna switching, 4×4 MIMO, BAW multiplexers

## Current SharkOS Gap (UL / DL)

No 5G NR UL or DL PHY (only raw I/Q power sweep overlaps part of the range).

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 5G FR1 Mid-Band (n2, n25, n41, n66)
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
