---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---

# Support LTE High-Band (B7, B30, B38, B40, B41) (UL + DL)

## Description

## Target Standard

- **Category:** 4G LTE Cellular
- **Signal / Standard:** LTE High-Band (B7, B30, B38, B40, B41)
- **Frequency Range:** 2300–2690 MHz
- **Special Hardware Required:** High-band BAW filters (steep skirt to avoid Wi-Fi/WCS bleed), TDD RF switches, 4×4 MIMO

## Current SharkOS Gap (UL / DL)

Partial only: SharkOS has verified live DL scan on B30 (PCI 330 @ 2354.9 MHz) + B7 DL scan + raw I/Q UL power sweep on B30/B7. Missing B38/B40/B41 TDD support, full LTE UL TX, and 4×4 MIMO.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LTE High-Band (B7, B30, B38, B40, B41)
- [ ] Downlink (RX/DL) verified on real hardware
- [ ] Uplink (TX/UL) verified on real hardware (or marked N/A if receive-only standard)
- [ ] Control commands synced between firmware and Android UI

## Signal Direction & Duplexing Matrix (Table 1: 5 types × TX/RX)

- [ ] DL + TX (Downlink transmit)
- [x] DL + RX (Downlink receive) — B30 PCI 330 @ 2354.9 MHz verified on COM4
- [ ] UL + TX (Uplink transmit)
- [ ] UL + RX (Uplink receive)
- [ ] Sidelink + TX (Device-to-device transmit)
- [ ] Sidelink + RX (Device-to-device receive)
- [ ] FDD + TX (Freq. division duplex transmit)
- [ ] FDD + RX (Freq. division duplex receive)
- [ ] TDD + TX (Time division duplex transmit)
- [ ] TDD + RX (Time division duplex receive)
