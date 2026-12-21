---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, cellular]
---

# Support 2G GSM (850 / 900 / 1800 / 1900) (UL + DL)

## Description

## Target Standard

- **Category:** Legacy Cellular
- **Signal / Standard:** 2G GSM (850 / 900 / 1800 / 1900)
- **Frequency Range:** 824–960 MHz; 1710–1990 MHz
- **Special Hardware Required:** TDMA baseband modem, high-peak-power PA (up to 2 W), SAW filters, SIM interface

## Current SharkOS Gap (UL / DL)

No UL or DL. Missing GSM TDMA baseband, 2 W PA, SIM interface, and low-band RF hardware.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 2G GSM (850 / 900 / 1800 / 1900)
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
