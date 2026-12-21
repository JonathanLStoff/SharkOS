---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ntn]
---

# Support 3GPP FR2-NTN Ku/Ka-Band (n247–248, n510–512) (UL + DL)

## Description

## Target Standard

- **Category:** Satellite / NTN
- **Signal / Standard:** 3GPP FR2-NTN Ku/Ka-Band (n247–248, n510–512)
- **Frequency Range:** 10.7–14.5 GHz; 17.3–30.0 GHz
- **Special Hardware Required:** Flat-panel electronically steered phased array (typically external/vehicular terminal, not handheld)

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires external Ku/Ka phased-array terminal.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 3GPP FR2-NTN Ku/Ka-Band (n247–248, n510–512)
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
