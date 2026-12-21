---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, broadcast]
---

# Support Mobile TV (ATSC 3.0 / ISDB-T / DMB) (UL + DL)

## Description

## Target Standard

- **Category:** Broadcast
- **Signal / Standard:** Mobile TV (ATSC 3.0 / ISDB-T / DMB)
- **Frequency Range:** 174–216 MHz (VHF); 470–698 MHz (UHF)
- **Special Hardware Required:** Demodulator tuner IC + telescoping whip or external USB-C dongle antenna

## Current SharkOS Gap (UL / DL)

No DL (receive-only broadcast). Requires VHF/UHF demodulator tuner.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Mobile TV (ATSC 3.0 / ISDB-T / DMB)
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
