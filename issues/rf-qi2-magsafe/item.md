---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, power]
---

# Support Qi2 / MagSafe (MPP) Wireless Charging (UL + DL)

## Description

## Target Standard

- **Category:** Wireless Power
- **Signal / Standard:** Qi2 / MagSafe (MPP) Wireless Charging
- **Frequency Range:** ~360 kHz (plus 127.7 kHz fallback)
- **Special Hardware Required:** High-frequency copper coil, permanent neodymium alignment magnet ring, NFC tag reader for accessories, WPC MPP controller

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires Qi2/MPP coil, magnets, and controller IC.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Qi2 / MagSafe (MPP) Wireless Charging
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
