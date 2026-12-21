---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, optical]
---

# Support LiDAR / Direct Time-of-Flight (dToF) (UL + DL)

## Description

## Target Standard

- **Category:** Optical / IR
- **Signal / Standard:** LiDAR / Direct Time-of-Flight (dToF)
- **Frequency Range:** ~905–940 nm infrared laser
- **Special Hardware Required:** VCSEL laser array + SPAD (Single-Photon Avalanche Diode) detector array

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires external dToF/LiDAR sensor module.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LiDAR / Direct Time-of-Flight (dToF)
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
