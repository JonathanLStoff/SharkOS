---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, cellular]
---

# Support 2G/3G CDMA2000 / EV-DO (UL + DL)

## Description

## Target Standard

- **Category:** Legacy Cellular
- **Signal / Standard:** 2G/3G CDMA2000 / EV-DO
- **Frequency Range:** 824–894 MHz; 1850–1990 MHz
- **Special Hardware Required:** Spread-spectrum CDMA baseband, rake receiver, tight power-control RFIC

## Current SharkOS Gap (UL / DL)

No UL or DL. Missing CDMA baseband/rake receiver and low-band RF front-end.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 2G/3G CDMA2000 / EV-DO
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
