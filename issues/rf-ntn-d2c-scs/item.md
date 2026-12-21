---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ntn]
---

# Support Direct-to-Cell Terrestrial (SCS) (UL + DL)

## Description

## Target Standard

- **Category:** Satellite / NTN
- **Signal / Standard:** Direct-to-Cell Terrestrial (SCS)
- **Frequency Range:** Standard cellular bands (e.g., 700, 850, 1900 MHz)
- **Special Hardware Required:** Standard LTE/5G phone RF hardware; satellite carries giant phased array and Doppler compensation

## Current SharkOS Gap (UL / DL)

No full UL or DL. Depends on full LTE/5G terrestrial UL+DL support plus Doppler/NTN handling.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Direct-to-Cell Terrestrial (SCS)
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
