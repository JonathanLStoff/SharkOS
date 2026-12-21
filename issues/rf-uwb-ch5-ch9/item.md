---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, uwb]
---

# Support Ultra-Wideband (UWB Ch. 5 & Ch. 9) (UL + DL)

## Description

## Target Standard

- **Category:** Short-Range / PAN
- **Signal / Standard:** Ultra-Wideband (UWB Ch. 5 & Ch. 9)
- **Frequency Range:** 6489.6 MHz & 7987.2 MHz (500 MHz BW)
- **Special Hardware Required:** Dedicated UWB SoC, 2–3 spatially separated UWB antennas for Angle-of-Arrival (AoA), nanosecond pulse generator

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires external UWB SoC (e.g., DW3000/SR150).

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Ultra-Wideband (UWB Ch. 5 & Ch. 9)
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
