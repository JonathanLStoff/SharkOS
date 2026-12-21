---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, radar]
---

# Support Short-Range Gesture / Presence Radar (e.g., Soli) (UL + DL)

## Description

## Target Standard

- **Category:** Radar / Acoustic
- **Signal / Standard:** Short-Range Gesture / Presence Radar (e.g., Soli)
- **Frequency Range:** 57–64 GHz (60 GHz ISM)
- **Special Hardware Required:** Miniature 60 GHz FMCW radar-on-chip with integrated micro-patch TX/RX antennas

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires external 60 GHz FMCW radar module.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Short-Range Gesture / Presence Radar (e.g., Soli)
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
