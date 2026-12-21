---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---

# Support NB-IoT / LTE-M (Cat-M1) (UL + DL)

## Description

## Target Standard

- **Category:** 4G Cellular IoT
- **Signal / Standard:** NB-IoT / LTE-M (Cat-M1)
- **Frequency Range:** 450 MHz–2.2 GHz (in-band/guard-band)
- **Special Hardware Required:** Narrowband ultra-low-power baseband, relaxed single-antenna (1T1R) RF chain

## Current SharkOS Gap (UL / DL)

No UL or DL. Missing NB-IoT / Cat-M1 baseband and full frequency coverage.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for NB-IoT / LTE-M (Cat-M1)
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
