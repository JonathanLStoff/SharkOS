---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ntn]
---

# Support 3GPP NTN L-Band (n255) (UL + DL)

## Description

## Target Standard

- **Category:** Satellite / NTN
- **Signal / Standard:** 3GPP NTN L-Band (n255)
- **Frequency Range:** 1525–1559 MHz (DL); 1626.5–1660.5 MHz (UL)
- **Special Hardware Required:** High-linearity L-band PA, high-sensitivity LNA, Doppler-shift-compensating TCXO/baseband

## Current SharkOS Gap (UL / DL)

No UL or DL. Below ESP32-S3 LO range; needs L-band NTN front-end.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 3GPP NTN L-Band (n255)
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
