---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---


# Support LTE Mid-Band FDD (B1, B2, B3, B4, B25, B66) (UL + DL)

## Description

## Target Standard

- **Category:** 4G LTE Cellular
- **Signal / Standard:** LTE Mid-Band FDD (B1, B2, B3, B4, B25, B66)
- **Frequency Range:** 1710–2200 MHz
- **Special Hardware Required:** 2×2 or 4×4 MIMO antenna array, BAW/FBAR filters, Carrier Aggregation (CA) diplexers

## Current SharkOS Gap (UL / DL)

Partial only: SharkOS has receive-only PSS/SSS DL scan (B1/B2/B3/B25/B66) and raw I/Q UL power sweep (B2/B25). Missing full LTE UL TX, MIMO, CA, and B4/B66/B2 overlap resolution.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LTE Mid-Band FDD (B1, B2, B3, B4, B25, B66)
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

## Comments

### 2026-12-21T22:37:26Z · @antigravity

Ambient DL+RX observed via ZY22H5JP3S adb: LTE Band 66 EARFCN=66836 PCI=365 TAC=33857 310-260 T-Mobile 10MHz (isNrAvailable=true, isEnDcAvailable=true).
