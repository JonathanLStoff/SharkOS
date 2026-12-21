---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, wifi]
---

# Support Wi-Fi 2.4 GHz (802.11b/g/n/ax/be) (UL + DL)

## Description

## Target Standard

- **Category:** Wi-Fi / WLAN
- **Signal / Standard:** Wi-Fi 2.4 GHz (802.11b/g/n/ax/be)
- **Frequency Range:** 2400–2483.5 MHz
- **Special Hardware Required:** Wi-Fi/BT combo SoC, 2×2 MIMO PCB/LDS antennas, BAW coexistence filter (blocks LTE B40/B41)

## Current SharkOS Gap (UL / DL)

Partial only: ESP32-S3 supports 802.11b/g/n (1×1) UL+DL. Missing 802.11ax (Wi-Fi 6), 802.11be (Wi-Fi 7), 2×2 MIMO, and BAW coexistence filter.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Wi-Fi 2.4 GHz (802.11b/g/n/ax/be)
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
