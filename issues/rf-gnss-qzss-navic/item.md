---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, gnss]
---

# Support QZSS (Japan) & NavIC / IRNSS (India) (UL + DL)

## Description

## Target Standard

- **Category:** Navigation / GNSS
- **Signal / Standard:** QZSS (Japan) & NavIC / IRNSS (India)
- **Frequency Range:** 1575.42 & 1176.45 MHz (NavIC also 2492.028 MHz S-band)
- **Special Hardware Required:** Dual-band L1+L5 GNSS IC (plus optional 2.49 GHz S-band front-end for legacy NavIC)

## Current SharkOS Gap (UL / DL)

No DL (passive GNSS). Requires L1+L5 / S-band NavIC front-end.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for QZSS (Japan) & NavIC / IRNSS (India)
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
