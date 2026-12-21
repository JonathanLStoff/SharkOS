---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---

# Support LTE-LAA Unlicensed (B46) (UL + DL)

## Description

## Target Standard

- **Category:** 4G LTE Cellular
- **Signal / Standard:** LTE-LAA Unlicensed (B46)
- **Frequency Range:** 5150–5925 MHz
- **Special Hardware Required:** 5 GHz receive-only/listen-before-talk (LBT) RFFE, Wi-Fi coexistence diplexer

## Current SharkOS Gap (UL / DL)

No UL or DL. 5 GHz band not supported on ESP32-S3.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LTE-LAA Unlicensed (B46)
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
