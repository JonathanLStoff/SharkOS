---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, automotive]
---

# Support C-V2X (Cellular Vehicle-to-Everything) (UL + DL)

## Description

## Target Standard

- **Category:** Automotive
- **Signal / Standard:** C-V2X (Cellular Vehicle-to-Everything)
- **Frequency Range:** 5855–5925 MHz (ITS 5.9 GHz band)
- **Special Hardware Required:** Dedicated 5.9 GHz sidelink (PC5) transceiver and high-isolation filter

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires external 5.9 GHz PC5 transceiver.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for C-V2X (Cellular Vehicle-to-Everything)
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
