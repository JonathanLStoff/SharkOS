---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, gnss]
---

# Support GPS (L1, L2, L5) (UL + DL)

## Description

## Target Standard

- **Category:** Navigation / GNSS
- **Signal / Standard:** GPS (L1, L2, L5)
- **Frequency Range:** 1575.42 MHz (L1); 1227.60 MHz (L2); 1176.45 MHz (L5)
- **Special Hardware Required:** Dual-band L1+L5 GNSS receiver IC, ultra-low-noise amplifier (LNA), high-stability TCXO, circularly polarized/ceramic antenna

## Current SharkOS Gap (UL / DL)

No DL (passive GNSS; N/A UL). Missing L1/L2/L5 GNSS front-end and active driver.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for GPS (L1, L2, L5)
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
