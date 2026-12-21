---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, wifi]
---


# Support Wi-Fi 5 GHz (802.11a/n/ac/ax/be) (UL + DL)

## Description

## Target Standard

- **Category:** Wi-Fi / WLAN
- **Signal / Standard:** Wi-Fi 5 GHz (802.11a/n/ac/ax/be)
- **Frequency Range:** 5150–5895 MHz
- **Special Hardware Required:** 5 GHz FEM (PA + LNA + SPDT switch), 160 MHz channel ADC/DAC, DFS radar-detection logic

## Current SharkOS Gap (UL / DL)

No UL or DL. ESP32-S3 is 2.4 GHz only.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Wi-Fi 5 GHz (802.11a/n/ac/ax/be)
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

## Comments

### 2026-12-21T22:37:26Z · @antigravity

Ambient DL+RX observed via ZY22H5JP3S adb: 5180 MHz 802.11ac WPA3-SAE -31 dBm (780 Mbps link).
