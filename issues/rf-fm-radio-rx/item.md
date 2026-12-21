---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, broadcast]
---

# Support FM Radio Receiver (legacy/budget phones) (UL + DL)

## Description

## Target Standard

- **Category:** Broadcast
- **Signal / Standard:** FM Radio Receiver (legacy/budget phones)
- **Frequency Range:** 87.5–108 MHz (76–90 MHz Japan)
- **Special Hardware Required:** FM tuner IC + wired 3.5 mm headphone cable acting as quarter-wave antenna

## Current SharkOS Gap (UL / DL)

No DL (receive-only broadcast). Requires external FM tuner IC + antenna.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for FM Radio Receiver (legacy/budget phones)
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
