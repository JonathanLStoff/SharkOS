---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, power]
---

# Support Reverse Wireless Power Share (UL + DL)

## Description

## Target Standard

- **Category:** Wireless Power
- **Signal / Standard:** Reverse Wireless Power Share
- **Frequency Range:** 110–148 kHz
- **Special Hardware Required:** Bidirectional full-bridge inverter inside the wireless charging IC

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires bidirectional wireless power inverter IC.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Reverse Wireless Power Share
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
