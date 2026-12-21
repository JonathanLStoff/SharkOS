---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, 5g]
---

# Support 5G FR2 mmWave Ka-Band (n257, n260, n261) (UL + DL)

## Description

## Target Standard

- **Category:** 5G NR Cellular
- **Signal / Standard:** 5G FR2 mmWave Ka-Band (n257, n260, n261)
- **Frequency Range:** 26.5–29.5 GHz; 37.0–40.0 GHz
- **Special Hardware Required:** Dual/triple beam-steering phased array AiP modules, coaxial IF feedlines, high-dissipation thermal spreader

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires dedicated mmWave AiP front-end.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 5G FR2 mmWave Ka-Band (n257, n260, n261)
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
