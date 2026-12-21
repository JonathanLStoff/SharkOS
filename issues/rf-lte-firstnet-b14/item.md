---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---

# Support LTE FirstNet Public Safety (B14) (UL + DL)

## Description

## Target Standard

- **Category:** 4G LTE Cellular
- **Signal / Standard:** LTE FirstNet Public Safety (B14)
- **Frequency Range:** 758–768 MHz (DL); 788–798 MHz (UL)
- **Special Hardware Required:** B14-capable RF front-end (RFFE), Band 14 duplexer, High-Power UE (HPUE) PA support

## Current SharkOS Gap (UL / DL)

No UL or DL. Below ESP32-S3 SDR LO min (~1842 MHz).

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LTE FirstNet Public Safety (B14)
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
