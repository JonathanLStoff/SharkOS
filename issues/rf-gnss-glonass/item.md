---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, gnss]
---

# Support GLONASS (G1, G2, G3) (UL + DL)

## Description

## Target Standard

- **Category:** Navigation / GNSS
- **Signal / Standard:** GLONASS (G1, G2, G3)
- **Frequency Range:** ~1602.0, 1246.0, 1202.025 MHz
- **Special Hardware Required:** FDMA-capable channelized GNSS front-end and wideband L1 SAW filter

## Current SharkOS Gap (UL / DL)

No DL (passive GNSS). Requires FDMA GNSS front-end.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for GLONASS (G1, G2, G3)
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
