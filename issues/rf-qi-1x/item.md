---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, power]
---

# Support Qi 1.x Inductive Charging (UL + DL)

## Description

## Target Standard

- **Category:** Wireless Power
- **Signal / Standard:** Qi 1.x Inductive Charging
- **Frequency Range:** 110–205 kHz
- **Special Hardware Required:** Planar Litz-wire copper receiver coil, ferrite shield sheet, synchronous rectifier PMIC

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires Qi coil + rectifier PMIC.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Qi 1.x Inductive Charging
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
