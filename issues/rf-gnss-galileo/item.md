---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, gnss]
---

# Support Galileo (E1, E5a, E5b, E6) (UL + DL)

## Description

## Target Standard

- **Category:** Navigation / GNSS
- **Signal / Standard:** Galileo (E1, E5a, E5b, E6)
- **Frequency Range:** 1575.42, 1176.45, 1207.14, 1278.75 MHz
- **Special Hardware Required:** Shared L1/E1 and L5/E5a RF front-end, multi-constellation correlator engine

## Current SharkOS Gap (UL / DL)

No DL (passive GNSS). Requires multi-constellation GNSS receiver.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Galileo (E1, E5a, E5b, E6)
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
