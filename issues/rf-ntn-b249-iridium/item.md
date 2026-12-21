---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ntn]
---

# Support NB-NTN TDD L-Band (Band 249 / Iridium) (UL + DL)

## Description

## Target Standard

- **Category:** Satellite / NTN
- **Signal / Standard:** NB-NTN TDD L-Band (Band 249 / Iridium)
- **Frequency Range:** 1616–1626.5 MHz
- **Special Hardware Required:** L-band TDD switch/PA, tight-tolerance crystal oscillator for LEO Doppler tracking

## Current SharkOS Gap (UL / DL)

No UL or DL. Below ESP32-S3 LO range; needs Iridium/L-band transceiver.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for NB-NTN TDD L-Band (Band 249 / Iridium)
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
