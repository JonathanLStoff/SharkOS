---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, cellular]
---

# Support 1G AMPS (Analog) (UL + DL)

## Description

## Target Standard

- **Category:** Legacy Cellular
- **Signal / Standard:** 1G AMPS (Analog)
- **Frequency Range:** 824–894 MHz
- **Special Hardware Required:** Analog FM transceiver, fixed whip/retractable antenna, crystal duplexer

## Current SharkOS Gap (UL / DL)

No UL or DL. Below ESP32-S3 SDR LO range (1840–2780 MHz); CC1101 only covers narrow sub-GHz ISM/limited bands without AMPS duplexer.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 1G AMPS (Analog)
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
