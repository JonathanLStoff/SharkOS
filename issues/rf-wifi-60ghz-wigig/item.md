---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, wifi]
---

# Support Wi-Fi 60 GHz (WiGig 802.11ad/ay) (UL + DL)

## Description

## Target Standard

- **Category:** Wi-Fi / WLAN
- **Signal / Standard:** Wi-Fi 60 GHz (WiGig 802.11ad/ay)
- **Frequency Range:** 57–71 GHz
- **Special Hardware Required:** Dedicated 60 GHz millimeter-wave phased-array module, multi-GHz baseband ADC/DAC

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires dedicated 60 GHz mmWave module.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Wi-Fi 60 GHz (WiGig 802.11ad/ay)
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
