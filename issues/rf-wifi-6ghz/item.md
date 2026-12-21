---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, wifi]
---

# Support Wi-Fi 6 GHz (Wi-Fi 6E / Wi-Fi 7 802.11be) (UL + DL)

## Description

## Target Standard

- **Category:** Wi-Fi / WLAN
- **Signal / Standard:** Wi-Fi 6 GHz (Wi-Fi 6E / Wi-Fi 7 802.11be)
- **Frequency Range:** 5925–7125 MHz
- **Special Hardware Required:** Tri-band Wi-Fi 7 SoC, 320 MHz channel synthesizer, 4096-QAM ultra-low-EVM PA, Multi-Link (MLO) dual-radio chains

## Current SharkOS Gap (UL / DL)

No UL or DL. ESP32-S3 is 2.4 GHz only.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Wi-Fi 6 GHz (Wi-Fi 6E / Wi-Fi 7 802.11be)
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
