---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---

# Support LTE CBRS Shared Spectrum (B48) (UL + DL)

## Description

## Target Standard

- **Category:** 4G LTE Cellular
- **Signal / Standard:** LTE CBRS Shared Spectrum (B48)
- **Frequency Range:** 3550–3700 MHz
- **Special Hardware Required:** 3.5 GHz TDD PA/LNA module, SAS-compliant modem firmware

## Current SharkOS Gap (UL / DL)

No UL or DL. Above ESP32-S3 SDR LO range (max ~2780 MHz).

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LTE CBRS Shared Spectrum (B48)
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
