---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, optical]
---

# Support 3D Face Unlock / Structured Light (UL + DL)

## Description

## Target Standard

- **Category:** Optical / IR
- **Signal / Standard:** 3D Face Unlock / Structured Light
- **Frequency Range:** ~940 nm infrared
- **Special Hardware Required:** VCSEL dot projector, flood illuminator, dedicated IR camera sensor

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires VCSEL projector + IR camera sensor.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 3D Face Unlock / Structured Light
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
