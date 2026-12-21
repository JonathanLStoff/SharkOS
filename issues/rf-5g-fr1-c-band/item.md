---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, 5g]
---

# Support 5G FR1 C-Band (n77, n78, n79) (UL + DL)

## Description

## Target Standard

- **Category:** 5G NR Cellular
- **Signal / Standard:** 5G FR1 C-Band (n77, n78, n79)
- **Frequency Range:** 3300–5000 MHz
- **Special Hardware Required:** Dedicated n77/n78/n79 PAMiD, ultra-wideband (100 MHz+ channel) transceiver, 4×4 MIMO

## Current SharkOS Gap (UL / DL)

No UL or DL. Above ESP32-S3 LO range; no 5G NR PHY.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 5G FR1 C-Band (n77, n78, n79)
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
