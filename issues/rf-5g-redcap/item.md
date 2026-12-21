---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, 5g]
---

# Support 5G RedCap (NR-Light) (UL + DL)

## Description

## Target Standard

- **Category:** 5G Cellular IoT
- **Signal / Standard:** 5G RedCap (NR-Light)
- **Frequency Range:** 410 MHz–7.125 GHz (20 MHz BW)
- **Special Hardware Required:** Simplified 1–2 RX antenna 5G baseband, reduced-bandwidth RF transceiver

## Current SharkOS Gap (UL / DL)

No UL or DL. Missing 5G RedCap baseband and wideband RF.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 5G RedCap (NR-Light)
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
