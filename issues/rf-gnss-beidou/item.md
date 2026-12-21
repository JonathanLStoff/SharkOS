---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, gnss]
---

# Support BeiDou (B1, B2a/b, B3) (UL + DL)

## Description

## Target Standard

- **Category:** Navigation / GNSS
- **Signal / Standard:** BeiDou (B1, B2a/b, B3)
- **Frequency Range:** 1561.098 / 1575.42; 1176.45 / 1207.14; 1268.52 MHz
- **Special Hardware Required:** Wideband GNSS LNA covering 1559–1610 MHz and 1164–1215 MHz

## Current SharkOS Gap (UL / DL)

No DL (passive GNSS). Requires multi-constellation GNSS receiver.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for BeiDou (B1, B2a/b, B3)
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
